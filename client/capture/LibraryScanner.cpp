#include "capture/LibraryScanner.h"

#include "JsonFileStore.h"
#include "capture/CaptureClock.h"
#include "capture/CaptureHash.h"
#include "capture/EyeState.h"

#include <QDir>
#include <QHash>
#include <QImage>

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

bool watermarkKeeps(const LibraryItem &item, LibraryScanner &scanner, ScanState &state,
                    bool cursorVoid)
{
    if (scanner.apiLevel() == 0 || scanner.mediaStoreVersion().isEmpty()) {
        const QString sha = item.bytes.isEmpty() ? QString() : sha256Hex(item.bytes);
        const qint64 size = item.bytesSize > 0 ? item.bytesSize : qint64(item.bytes.size());
        return state.windowsIsNew(QString(), item.relativePath, size,
                                  item.mtime.isValid() ? item.mtime.toMSecsSinceEpoch() : 0, sha);
    }
    if (cursorVoid)
        return true;
    if (scanner.apiLevel() < 30) {
        const qint64 mark = state.dateAddedMark();
        return item.dateAddedMs > mark - k48hMs;
    }
    return item.generationAdded > state.generationAdded();
}

/// D-19. Stage 1 reads the frame, never `LibraryItem::thumbnail`: that is a 64 px JPEG-70
/// replica built for the block hash and the chip, and W1 measured YuNet finding a face on it
/// in 33 of 413 frames (8.0%) against 248 of 413 (60.0%) on the frame. `eyeStageImage` decodes
/// only as far as the detector's own letterbox edge, so the second decode this costs is a
/// fraction of a full one. K38: enumerate is allowed to leave bytes empty, so the frame comes
/// through the same seam approve opens.
QByteArray eyeStageBytesFor(const ScanOffer &offer, LibraryScanner *scanner)
{
    if (!offer.item.bytes.isEmpty())
        return eyeStageImage(offer.item.bytes);
    if (!scanner)
        return {};
    return eyeStageImage(scanner->loadBytes(offer.key));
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

/// W3, decided 2026-09-06 without a device. `MediaStore.getVersion()` was section 2's only
/// guard, and a Google Photos purge deletes and re-inserts rows. Either the re-inserted rows
/// get fresh generations, in which case the watermark already catches them, or the purge reset
/// the counter, in which case every re-inserted row sits below the mark and is skipped in
/// silence. The second condition costs one comparison on a path that runs once per pass, so it
/// is added rather than measured -- a later real purge confirms it and does not unblock it.
///
/// The signature of a reset is that the library's own highest generation falls below the
/// highest an earlier pass enumerated. Nothing else can produce that: an insert only raises the
/// live maximum, and a plain delete of the newest rows lowers it too but costs only one bounded
/// pass whose already-imported rows the sha check drops. The test is deliberately not "a row
/// below the mark the index does not hold": K38 lets `enumerate()` return metadata with no
/// bytes, so on the one platform this guard exists for there is no sha to test with, and a row
/// declined by the traveler or lying outside the trip window would fire it on every open.
bool generationCursorVoid(const GenerationCursorInput &in)
{
    if (!in.storedVersion.isEmpty() && in.liveVersion != in.storedVersion)
        return true;
    if (!in.generationPlatform || !in.sawRows || in.seenHighWater <= 0)
        return false;
    return in.liveMax < in.seenHighWater;
}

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
            const QDateTime now = m_clock ? m_clock->utcNow()
                                         : QDateTime::currentDateTimeUtc();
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
    const bool windows = m_scanner->apiLevel() == 0
        || m_scanner->mediaStoreVersion().isEmpty();
    GenerationCursorInput cursor;
    cursor.liveVersion = m_scanner->mediaStoreVersion();
    cursor.storedVersion = m_state->mediaStoreVersion();
    cursor.seenHighWater = m_state->generationSeen();
    cursor.sawRows = !raw.isEmpty();
    cursor.generationPlatform = m_scanner->apiLevel() >= 30;
    for (const LibraryItem &item : raw)
        cursor.liveMax = qMax(cursor.liveMax, item.generationAdded);
    const bool cursorVoid = !windows && generationCursorVoid(cursor);
    QVector<LibraryItem> kept;
    for (const LibraryItem &item : raw) {
        if (!windows && !item.bytes.isEmpty()
            && indexHasSha(m_index, sha256Hex(item.bytes)))
            continue;
        if (!watermarkKeeps(item, *m_scanner, *m_state, cursorVoid))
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
        if (copy.thumbnail.isEmpty() && !copy.isVideo && m_scanner) {
            copy.thumbnail = m_scanner->loadThumbnail(copy.key);
        }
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
        // The eye stage costs a decode of the frame per member and can only ever move a
        // winner inside a set that has a rival: suggestFrames on one input returns that
        // input whatever the flag says. A group of one is charged nothing.
        const bool eyeCanMove = m_eye && g.ids.size() > 1;
        for (const ScanOffer &offer : m_offers) {
            if (!g.ids.contains(offer.key))
                continue;
            byKey.insert(offer.key, offer);
            FrameScoreInput s;
            s.id = offer.key;
            // Sharpness stays on the thumbnail. It is a comparison inside one group, every
            // member of which is measured at the same scale, and W1's 41-group reading of the
            // ranking was taken there; moving it is a change no measurement covers yet.
            s.laplacian = laplacianVariance(QImage::fromData(offer.item.thumbnail));
            s.bytes = offer.item.bytesSize;
            s.instant = offer.instant.utc;
            if (eyeCanMove)
                s.closedEye = m_eye->hasClosedEye(eyeStageBytesFor(offer, m_scanner));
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
    // A void cursor voids the whole cursor, and `generation_added` is part of it. It counts on
    // the counter that just reset, so leaving it standing hides the library again on the very
    // next pass -- one full pass, then the same silence, which is the hole rather than its
    // repair. Re-baselining to zero is not an advance, so K38 is untouched: an approval is
    // still the only thing that moves this mark forward, and the rows below it are re-offered
    // exactly as they are on a first run, which is what the device state now is.
    if (cursorVoid && cursor.generationPlatform)
        m_state->setGenerationAdded(0);
    // The high water is what the library showed this pass, not what the traveler approved,
    // so it is written whether or not anything is approved. A void cursor re-baselines it
    // downward; otherwise it only ever rises. An empty enumerate measures nothing and is
    // left alone, so a permission race cannot silently retire the guard -- and neither can a
    // library whose highest generation reads zero, which is a counter saying nothing rather
    // than a counter that fell: writing that zero would leave `seenHighWater <= 0` and disarm
    // guard two for good.
    if (!windows && cursor.generationPlatform && cursor.sawRows && cursor.liveMax > 0
        && (cursorVoid || cursor.liveMax > m_state->generationSeen())) {
        m_state->setGenerationSeen(cursor.liveMax);
    }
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
