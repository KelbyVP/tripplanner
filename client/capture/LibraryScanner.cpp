#include "capture/LibraryScanner.h"

#include "JsonFileStore.h"
#include "capture/CaptureClock.h"
#include "capture/CaptureHash.h"

#include <QDir>
#include <QHash>
#include <QImage>
#include <QTimeZone>

namespace {

const qint64 k48hMs = 48LL * 3600LL * 1000LL;

QString accessName(LibraryAccess a)
{
    if (a == LibraryAccess::Full || a == LibraryAccess::Legacy)
        return QStringLiteral("full");
    if (a == LibraryAccess::Partial)
        return QStringLiteral("partial");
    return QStringLiteral("denied");
}

bool canScan(LibraryAccess a)
{
    return a == LibraryAccess::Full || a == LibraryAccess::Legacy;
}

bool indexHasSha(CaptureIndex *index, const QString &sha)
{
    if (!index)
        return false;
    for (const CaptureRecord &row : index->listVisible()) {
        if (row.sha256 == sha)
            return true;
    }
    for (const CaptureRecord &row : index->listTrash()) {
        if (row.sha256 == sha)
            return true;
    }
    return false;
}

bool watermarkKeeps(const LibraryItem &item, LibraryScanner &scanner, ScanState &state)
{
    if (scanner.apiLevel() == 0 || scanner.mediaStoreVersion().isEmpty()) {
        const QString sha = item.bytes.isEmpty() ? QString() : sha256Hex(item.bytes);
        const qint64 size = item.bytesSize > 0 ? item.bytesSize : qint64(item.bytes.size());
        return state.windowsIsNew(QString(), item.relativePath, size,
                                  item.mtime.isValid() ? item.mtime.toMSecsSinceEpoch() : 0, sha);
    }
    const QString live = scanner.mediaStoreVersion();
    if (live != state.mediaStoreVersion() && !state.mediaStoreVersion().isEmpty())
        return true;
    if (scanner.apiLevel() < 30) {
        const qint64 mark = state.dateAddedMark();
        return item.dateAddedMs > mark - k48hMs;
    }
    return item.generationAdded > state.generationAdded();
}

DayStamp stampFrom(const BindResult &bind, const MediaInstant &instant)
{
    DayStamp stamp;
    stamp.date = bind.dayDate;
    stamp.dayId = bind.dayId;
    stamp.offsetSource = instant.offsetSource;
    if (bind.shipOffsetMin.has_value())
        stamp.shipOffsetMin = *bind.shipOffsetMin;
    return stamp;
}

} // namespace

LibraryAccess resolveLibraryAccess(bool readMediaImages, bool readMediaVideo,
                                   bool visualUserSelected, bool readExternalStorage)
{
    if (readMediaImages && readMediaVideo)
        return LibraryAccess::Full;
    if (visualUserSelected)
        return LibraryAccess::Partial;
    if (readExternalStorage)
        return LibraryAccess::Legacy;
    return LibraryAccess::Denied;
}

QByteArray LibraryScanner::loadBytes(const QString &key) const
{
    for (const LibraryItem &item : enumerate()) {
        if (item.key == key)
            return item.bytes;
    }
    return {};
}

void LibraryScan::setScanner(LibraryScanner *scanner)
{
    m_scanner = scanner;
}

void LibraryScan::setState(ScanState *state)
{
    m_state = state;
}

void LibraryScan::setIndex(CaptureIndex *index)
{
    m_index = index;
}

void LibraryScan::setMediaRoot(const QString &root)
{
    m_mediaRoot = root;
}

void LibraryScan::setPlatform(IPlatformServices *platform)
{
    m_platform = platform;
}

void LibraryScan::setStorage(StorageSource *storage)
{
    m_storage = storage;
}

void LibraryScan::setClock(ClockSource *clock)
{
    m_clock = clock;
}

void LibraryScan::setTrip(const TripWindow &trip)
{
    m_trip = trip;
}

void LibraryScan::setEye(EyeState *eye)
{
    m_eye = eye;
}

ScanGateResult LibraryScan::open()
{
    m_offers.clear();
    m_toast.clear();
    ScanGateResult gate;
    if (!m_scanner || !m_state)
        return gate;
    m_state->load();
    LibraryAccess live = m_scanner->access();
    gate.access = live;
    if (!canScan(live)) {
        if (m_state->hasRefusedPrompt()) {
            gate.outcome = ScanOutcome::FallbackPicker;
            return gate;
        }
        if (live == LibraryAccess::Denied) {
            gate.prompted = m_scanner->requestAccess();
            live = m_scanner->access();
            gate.access = live;
            if (canScan(live)) {
                gate.outcome = ScanOutcome::Scanned;
            }
        }
        if (!canScan(live)) {
            const QDateTime now = QDateTime::fromMSecsSinceEpoch(0, QTimeZone::UTC);
            m_state->setPromptRefusedAt(now.toString(Qt::ISODate));
            m_state->setAccessLevel(accessName(live));
            m_state->save();
            gate.outcome = ScanOutcome::FallbackPicker;
            gate.toast = true;
            m_toast = QStringLiteral("Pick photos yourself.");
            return gate;
        }
    }

    gate.outcome = ScanOutcome::Scanned;
    if (m_trip.days.isEmpty())
        return gate;
    m_state->setAccessLevel(accessName(live));
    const QVector<LibraryItem> raw = m_scanner->enumerate();
    QVector<LibraryItem> kept;
    for (const LibraryItem &item : raw) {
        const bool windows = m_scanner->apiLevel() == 0
            || m_scanner->mediaStoreVersion().isEmpty();
        if (!windows && !item.bytes.isEmpty()
            && indexHasSha(m_index, sha256Hex(item.bytes)))
            continue;
        if (!watermarkKeeps(item, *m_scanner, *m_state))
            continue;
        MediaInstantInput in;
        in.kind = item.isVideo ? QStringLiteral("video") : QStringLiteral("photo");
        in.bytes = item.bytes;
        in.dateTakenMs = item.dateTakenMs;
        in.mtime = item.mtime;
        in.tripStart = m_trip.start;
        in.tripEnd = m_trip.end;
        in.trip = m_trip;
        const MediaInstant instant = item.prefixInstant.valid
            ? item.prefixInstant
            : resolveMediaInstant(in);
        if (!instant.valid)
            continue;
        BindResult bind = bindDay(instant.utc, m_trip, item.coords);
        if (instant.forceNeedsDay) {
            bind.needsDay = true;
            bind.dayDate.clear();
            bind.dayId.clear();
            bind.shipOffsetMin.reset();
        }
        if (!bind.inWindow)
            continue;
        LibraryItem copy = item;
        if (!item.bytes.isEmpty())
            copy.bytesSize = item.bytes.size();
        kept.append(copy);
        ScanOffer offer;
        offer.key = item.key;
        offer.item = copy;
        offer.bind = bind;
        offer.instant = instant;
        m_offers.append(offer);
    }

    QVector<HashFrame> frames;
    frames.reserve(m_offers.size());
    for (const ScanOffer &offer : m_offers) {
        HashFrame f;
        f.id = offer.key;
        f.filename = offer.item.filename;
        f.instant = offer.instant.utc;
        f.thumbnail = offer.item.thumbnail;
        f.isVideo = offer.item.isVideo;
        frames.append(f);
    }
    GroupDecodeStats stats;
    const QVector<DuplicateGroup> groups = groupDuplicates(frames, &stats);
    QVector<ScanOffer> grouped;
    for (const DuplicateGroup &g : groups) {
        QVector<FrameScoreInput> scores;
        QHash<QString, ScanOffer> byKey;
        for (const ScanOffer &offer : m_offers) {
            if (!g.ids.contains(offer.key))
                continue;
            byKey.insert(offer.key, offer);
            FrameScoreInput s;
            s.id = offer.key;
            s.laplacian = laplacianVariance(QImage::fromData(offer.item.thumbnail));
            s.bytes = offer.item.bytesSize;
            s.instant = offer.instant.utc;
            if (m_eye)
                s.closedEye = m_eye->hasClosedEye(offer.item.thumbnail);
            scores.append(s);
        }
        const FrameSuggestion sug = suggestFrames(scores);
        ScanOffer winner = byKey.value(sug.suggestedId);
        if (winner.key.isEmpty())
            winner = byKey.value(g.ids.at(0));
        winner.group = g;
        winner.suggestion = sug;
        winner.key = winner.item.key;
        grouped.append(winner);
    }
    m_offers = grouped;
    if (!m_scanner->mediaStoreVersion().isEmpty())
        m_state->setMediaStoreVersion(m_scanner->mediaStoreVersion());
    m_state->save();
    return gate;
}

ImportResult LibraryScan::approve(const QString &key)
{
    ImportResult result;
    ScanOffer chosen;
    for (const ScanOffer &offer : m_offers) {
        if (offer.key == key) {
            chosen = offer;
            break;
        }
    }
    if (chosen.key.isEmpty()) {
        for (const ScanOffer &offer : m_offers) {
            if (offer.group.ids.contains(key)) {
                chosen = offer;
                chosen.item.key = key;
                break;
            }
        }
    }
    if (chosen.item.bytes.isEmpty() && m_scanner) {
        QByteArray loaded = m_scanner->loadBytes(key);
        if (loaded.isEmpty()) {
            for (const LibraryItem &item : m_scanner->enumerate()) {
                if (item.key == key) {
                    loaded = item.bytes;
                    chosen.item = item;
                    chosen.key = key;
                    break;
                }
            }
        }
        if (!loaded.isEmpty()) {
            chosen.item.bytes = loaded;
            chosen.item.bytesSize = loaded.size();
            chosen.key = key;
        }
    }
    if (chosen.item.bytes.isEmpty())
        return result;

    MediaImport importer;
    importer.setIndex(m_index);
    importer.setStorage(m_storage);
    importer.setClock(m_clock);
    importer.setPlatform(m_platform);
    importer.setMediaRoot(m_mediaRoot);
    importer.setImportRoute(QStringLiteral("scan"));
    importer.setDayStamp(stampFrom(chosen.bind, chosen.instant));
    PickedPhoto photo;
    photo.bytes = chosen.item.bytes;
    photo.filename = chosen.item.filename;
    photo.mime = chosen.item.mime;
    photo.kind = chosen.item.kind.isEmpty()
        ? (chosen.item.isVideo ? QStringLiteral("video") : QStringLiteral("photo"))
        : chosen.item.kind;
    result = importer.ingest({photo});
    if (result.added < 1)
        return result;
    if (m_state) {
        if (chosen.item.generationAdded > m_state->generationAdded())
            m_state->setGenerationAdded(chosen.item.generationAdded);
        if (m_scanner && (m_scanner->apiLevel() == 0 || m_scanner->mediaStoreVersion().isEmpty())) {
            m_state->markWindowsSeen(QString(), chosen.item.relativePath, chosen.item.bytesSize,
                                     chosen.item.mtime.isValid()
                                         ? chosen.item.mtime.toMSecsSinceEpoch()
                                         : 0,
                                     sha256Hex(chosen.item.bytes));
        }
        if (m_scanner && !m_scanner->mediaStoreVersion().isEmpty())
            m_state->setMediaStoreVersion(m_scanner->mediaStoreVersion());
        if (m_scanner && m_scanner->apiLevel() > 0 && m_scanner->apiLevel() < 30) {
            if (chosen.item.dateAddedMs > m_state->dateAddedMark())
                m_state->setDateAddedMark(chosen.item.dateAddedMs);
            m_state->setWatermarkKind(QStringLiteral("date_added"));
        }
        m_state->save();
    }
    return result;
}
