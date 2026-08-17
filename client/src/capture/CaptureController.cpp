#include "CaptureController.h"

#include "CaptureIndex.h"
#include "CaptureSources.h"
#include "ClockAnchor.h"
#include "EyeState.h"
#include "FolderLibraryScanner.h"
#include "FixtureTrip.h"
#include "IPlatformServices.h"
#include "ISpeechController.h"
#include "MediaImport.h"
#include "PhotoPicker.h"
#include "TripDataParser.h"

#include <algorithm>

#include <QAbstractListModel>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QTimer>
#include <QUuid>
#include <QVector>

namespace {

const qint64 kMib = 1024 * 1024;
const qint64 kMinFree = 50 * kMib;
const qint64 kVideoPad = 200 * kMib;
const qint64 kSmoothBudget = 400 * kMib;
const qint64 kStandardBudget = 600 * kMib;
const int kClipCapS = 180;
const QRegularExpression kDayFolder(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));

QString shaHex(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QString extForKind(const QString &kind)
{
    if (kind == QLatin1String("voice"))
        return QStringLiteral(".m4a");
    if (kind == QLatin1String("video"))
        return QStringLiteral(".mp4");
    return QStringLiteral(".jpg");
}

QString mimeForKind(const QString &kind)
{
    if (kind == QLatin1String("voice"))
        return QStringLiteral("audio/mp4");
    if (kind == QLatin1String("video"))
        return QStringLiteral("video/mp4");
    return QStringLiteral("image/jpeg");
}

CaptureController *s_capture = nullptr;

} // namespace

class RecentCaptureModel : public QAbstractListModel
{
public:
    enum Role {
        KindRole = Qt::UserRole + 1,
        PathRole,
        DayDateRole,
        WallAtRole
    };

    explicit RecentCaptureModel(QObject *parent = nullptr)
        : QAbstractListModel(parent)
    {
    }

    void setRows(const QVector<CaptureRecord> &rows)
    {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : m_rows.size();
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
            return {};
        const CaptureRecord &row = m_rows.at(index.row());
        switch (role) {
        case KindRole:
            return row.kind;
        case PathRole:
            return row.path;
        case DayDateRole:
            return row.dayDate;
        case WallAtRole:
            return row.wallAt;
        default:
            return {};
        }
    }

    QHash<int, QByteArray> roleNames() const override
    {
        return {
            {KindRole, "kind"},
            {PathRole, "path"},
            {DayDateRole, "dayDate"},
            {WallAtRole, "wallAt"},
        };
    }

private:
    QVector<CaptureRecord> m_rows;
};

CaptureController::CaptureController(QObject *parent)
    : QObject(parent)
    , m_recent(new RecentCaptureModel(this))
    , m_levelPoll(new QTimer(this))
{
    s_capture = this;
    // QML binds Capture.level. MediaSource is not a QObject.
    m_levelPoll->setInterval(50);
    connect(m_levelPoll, &QTimer::timeout, this, &CaptureController::pollLevel);
}

CaptureController::~CaptureController()
{
    if (s_capture == this)
        s_capture = nullptr;
}

CaptureController *CaptureController::create(QQmlEngine *, QJSEngine *)
{
    auto *c = new CaptureController(nullptr);
    // Today may create first and miss this instance. Stamp the live fixture day.
    if (FixtureTrip *trip = FixtureTrip::instance()) {
        const TripData &data = trip->data();
        DayStamp stamp = resolveDayOffset(data.extra);
        if (data.date.isValid())
            stamp.date = data.date.toString(QStringLiteral("yyyy-MM-dd"));
        stamp.portName = splitOnce(data.portTitle, QLatin1Char(',')).first.trimmed();
        c->setDayStamp(stamp);
        QVector<DayOffset> days;
        QDate first;
        QDate last;
        for (const TripData &day : trip->days()) {
            DayOffset off;
            if (day.date.isValid())
                off.date = day.date.toString(QStringLiteral("yyyy-MM-dd"));
            off.dayId = off.date;
            const DayStamp dayStamp = resolveDayOffset(day.extra);
            off.offsetMin = dayStamp.shipOffsetMin;
            off.hasOffset = dayStamp.offsetSource == QLatin1String("day_field");
            days.append(off);
            if (!day.date.isValid()) continue;
            if (!first.isValid() || day.date < first)
                first = day.date;
            if (!last.isValid() || day.date > last)
                last = day.date;
        }
        c->setDayOffsets(days);
        if (first.isValid() && last.isValid()) {
            TripWindow window;
            window.first = first;
            window.last = last;
            c->setTripWindow(window);
        }
    }
    return c;
}

CaptureController *CaptureController::instance()
{
    return s_capture;
}

void CaptureController::setMode(const QString &mode)
{
    if (mode != QLatin1String("photo") && mode != QLatin1String("video"))
        return;
    if (m_mode == mode)
        return;
    m_mode = mode;
    emit modeChanged();
}

void CaptureController::setQuality(const QString &quality)
{
    if (quality != QLatin1String("smooth") && quality != QLatin1String("standard"))
        return;
    if (m_quality == quality)
        return;
    m_quality = quality;
    emit qualityChanged();
}

int CaptureController::clipRemainS() const
{
    if (m_state != QLatin1String("recording") || !m_clock || !m_startedUtc.isValid())
        return 0;
    const qint64 elapsed = m_clock->utcNow().toSecsSinceEpoch()
        - m_startedUtc.toSecsSinceEpoch();
    const int remain = kClipCapS - static_cast<int>(elapsed);
    return remain > 0 ? remain : 0;
}

double CaptureController::level() const
{
    if (m_state != QLatin1String("recording") || !m_media)
        return 0;
    return m_media->level();
}

QAbstractItemModel *CaptureController::recentModel() const
{
    return m_recent;
}

void CaptureController::startVoice()
{
    if (!m_media || !m_clock || !m_storage || !m_index)
        return;
    // A second press ends a locked take. Release is ignored while locked.
    if (m_state == QLatin1String("recording") && m_voiceLocked
        && m_activeKind == QLatin1String("voice")) {
        stopVoice();
        return;
    }
    if (m_state == QLatin1String("recording") || m_state == QLatin1String("saving"))
        return;
    if (!m_media->micGranted()) {
        setState(QStringLiteral("denied"));
        setToast(QStringLiteral("Need the mic"));
        return;
    }
    if (refuseIfFull(false))
        return;
    warnIfTight();
    if (!m_media->start(QStringLiteral("voice"))) {
        setState(QStringLiteral("denied"));
        setToast(QStringLiteral("Need the mic"));
        return;
    }
    m_activeKind = QStringLiteral("voice");
    m_startedUtc = m_clock->utcNow();
    m_voiceLocked = false;
    setState(QStringLiteral("recording"));
    if (m_firstUseDone)
        setToast(QStringLiteral("Recording"));
}

void CaptureController::stopVoice()
{
    if (m_state != QLatin1String("recording")
        || m_activeKind != QLatin1String("voice")) {
        return;
    }
    finishTake(QStringLiteral("voice"));
}

void CaptureController::lockVoice()
{
    if (m_state != QLatin1String("recording") || m_voiceLocked)
        return;
    m_voiceLocked = true;
    emit stateChanged();
}

void CaptureController::openCamera()
{
    if (!m_media)
        return;
    if (m_state == QLatin1String("recording") || m_state == QLatin1String("saving"))
        return;
    if (!m_media->cameraGranted()) {
        setState(QStringLiteral("denied"));
        setToast(QStringLiteral("Need the camera"));
        return;
    }
    m_cameraOpen = true;
    setState(QStringLiteral("preview"));
}

void CaptureController::closeCamera()
{
    m_cameraOpen = false;
    if (m_state == QLatin1String("preview"))
        setState(QStringLiteral("idle"));
}

void CaptureController::takePhoto()
{
    if (!m_media || !m_clock || !m_storage || !m_index)
        return;
    if (m_state == QLatin1String("recording") || m_state == QLatin1String("saving"))
        return;
    if (!m_media->cameraGranted()) {
        setState(QStringLiteral("denied"));
        setToast(QStringLiteral("Need the camera"));
        return;
    }
    if (refuseIfFull(false))
        return;
    warnIfTight();
    finishTake(QStringLiteral("photo"));
}

void CaptureController::startVideo()
{
    if (!m_media || !m_clock || !m_storage || !m_index)
        return;
    if (m_state == QLatin1String("recording") || m_state == QLatin1String("saving"))
        return;
    if (!m_media->cameraGranted()) {
        setState(QStringLiteral("denied"));
        setToast(QStringLiteral("Need the camera"));
        return;
    }
    if (refuseIfFull(true))
        return;
    warnIfTight();
    m_media->start(QStringLiteral("video"));
    m_activeKind = QStringLiteral("video");
    m_startedUtc = m_clock->utcNow();
    setState(QStringLiteral("recording"));
}

void CaptureController::stopVideo()
{
    if (m_state != QLatin1String("recording")
        || m_activeKind != QLatin1String("video")) {
        return;
    }
    finishTake(QStringLiteral("video"));
}

void CaptureController::requestImport()
{
    if (!m_picker || !m_index || !m_storage || !m_clock)
        return;
    if (m_state == QLatin1String("recording"))
        return;
    if (refuseIfFull(false))
        return;
    m_picker->requestPick();
}

void CaptureController::setPhotoPicker(PhotoPicker *picker)
{
    if (m_picker)
        disconnect(m_picker, nullptr, this, nullptr);
    m_picker = picker;
    if (!m_picker)
        return;
    connect(m_picker, &PhotoPicker::picked, this, &CaptureController::onPicked);
}

void CaptureController::setSpeech(ISpeechController *speech)
{
    m_speech = speech;
}

void CaptureController::setLibraryScanner(LibraryScanner *scanner)
{
    if (m_scanner)
        disconnect(m_scanner, nullptr, this, nullptr);
    m_scanner = scanner;
    if (!m_scanner)
        return;
    connect(m_scanner, &LibraryScanner::enumerated, this, &CaptureController::onEnumerated);
}

void CaptureController::setEyeState(EyeState *eyes)
{
    m_eyes = eyes;
}

void CaptureController::setTripWindow(const TripWindow &window)
{
    m_trip = window;
}

TripWindow CaptureController::tripWindow() const
{
    return m_trip;
}

void CaptureController::setDayOffsets(const QVector<DayOffset> &days)
{
    m_days = days;
}

QVector<DayOffset> CaptureController::dayOffsets() const
{
    return m_days;
}

void CaptureController::rememberScanFolder(const QString &folder)
{
    if (folder.isEmpty()) return;
    if (m_scanState.windowsFolders.isEmpty())
        m_scanState = ScanState::load(scanStatePath());
    if (!m_scanState.windowsFolders.contains(folder))
        m_scanState.windowsFolders.append(folder);
    m_scanState.save(scanStatePath());
    if (auto *fs = dynamic_cast<FolderLibraryScanner *>(m_scanner)) {
        QStringList folders = fs->folders();
        if (!folders.contains(folder))
            folders.append(folder);
        fs->setFolders(folders);
    }
}

void CaptureController::setOccasionWindows(const QVector<OccasionWindow> &occasions)
{
    m_occasions = occasions;
}

QVector<ScanProposal> CaptureController::scanProposals() const
{
    return m_proposals;
}

bool CaptureController::promotionAllowed(const QString &id) const
{
    if (!m_index)
        return false;
    return m_index->get(id).screenState == QLatin1String("screened");
}

QString CaptureController::scanStatePath() const
{
    return QDir(capturesRoot()).filePath(QStringLiteral("scan_state.json"));
}

const LibraryItem *CaptureController::offeredItem(const QString &itemId) const
{
    for (const LibraryItem &item : m_offered) {
        if (item.itemId == itemId)
            return &item;
    }
    return nullptr;
}

void CaptureController::scanOnOpen()
{
    writeAnchorFromNow();
    if (!m_scanner)
        return;
    m_scanState = ScanState::load(scanStatePath());
    const ScanAccess access = m_scanner->access();
    if (access == ScanAccess::Partial)
        m_scanState.accessLevel = QStringLiteral("partial");
    else if (access == ScanAccess::Denied)
        m_scanState.accessLevel = QStringLiteral("denied");
    else
        m_scanState.accessLevel = QStringLiteral("full");
    if (!scanAllowed(access)) {
        if (m_scanState.promptRefusedAt.isEmpty()) {
            m_scanner->requestPermission();
            m_scanState.promptRefusedAt = QStringLiteral("1");
            setToast(QStringLiteral("Pick photos yourself."));
            m_scanState.save(scanStatePath());
        }
        m_proposals.clear();
        m_offered.clear();
        return;
    }
    if (auto *folder = dynamic_cast<FolderLibraryScanner *>(m_scanner)) {
        if (folder->folders().isEmpty() && !m_scanState.windowsFolders.isEmpty())
            folder->setFolders(m_scanState.windowsFolders);
    }
    m_scanner->requestEnumerate();
}

void CaptureController::onEnumerated(const QVector<LibraryItem> &items)
{
    ScanContext ctx;
    ctx.state = &m_scanState;
    ctx.eyes = m_eyes;
    ctx.trip = m_trip;
    ctx.days = m_days;
    ctx.occasions = m_occasions;
    if (m_scanner) {
        const QString live = m_scanner->mediaStoreVersion();
        ctx.versionChanged = !m_scanState.mediaStoreVersion.isEmpty() && !live.isEmpty()
            && live != m_scanState.mediaStoreVersion;
        if (!live.isEmpty())
            m_scanState.mediaStoreVersion = live;
        if (m_scanner->apiLevel() > 0 && m_scanner->apiLevel() < 30)
            m_scanState.watermarkKind = QStringLiteral("date_added");
    }
    m_proposals = buildProposals(items, ctx, &m_offered);
    m_scanState.save(scanStatePath());
}

void CaptureController::approveScan(const QString &itemId)
{
    if (!m_index || !m_storage || !m_clock)
        return;
    const LibraryItem *item = offeredItem(itemId);
    if (!item)
        return;
    PickedMedia picked;
    picked.bytes = item->bytes;
    picked.filename = item->filename;
    picked.mime = item->mime;
    MediaImport importer(capturesRoot(), m_index, m_storage, m_clock, m_platform);
    importer.setImportRoute(QStringLiteral("scan"));
    importer.setLibraryOrder(item->generationAdded, item->folderRoot);
    importer.setWriteOccasion(false);
    InstantInput in = item->instant;
    in.isVideo = item->isVideo;
    if (in.dateTakenMs == 0)
        in.dateTakenMs = item->dateTakenMs;
    if (in.mtimeMs == 0)
        in.mtimeMs = item->mtimeMs;
    if (in.videoDateTakenMs == 0)
        in.videoDateTakenMs = item->dateTakenMs;
    const InstantFacts facts = resolveInstant(in, m_days);
    BindInput bind;
    bind.utc = facts.bindable ? facts.utc : QDateTime();
    bind.days = m_days;
    bind.occasions = m_occasions;
    bind.hasFix = item->hasLocation;
    bind.lat = item->lat;
    bind.lon = item->lon;
    const BindResult day = bindDay(bind);
    if (!day.needsDay && !day.dayDate.isEmpty()) {
        importer.setBoundDay(day.dayDate, day.dayId, day.offsetMin, facts.offsetSource,
                             facts.utc);
    } else if (facts.utc.isValid()) {
        importer.setBoundInstant(facts.utc, facts.offsetSource);
    }
    const QVector<CaptureRecord> vis = m_index->listVisible();
    if (!vis.isEmpty())
        importer.setJoinScope(vis.last().scopeKind, vis.last().scopeId);
    const MediaImport::Outcome out = importer.importPicked({picked});
    if (out.duplicates > 0) {
        setToast(QStringLiteral("Already imported"));
    } else if (out.imported < 1) {
        return;
    }
    if (item->generationAdded > m_scanState.generationAdded)
        m_scanState.generationAdded = item->generationAdded;
    if (item->dateAddedMs > m_scanState.dateAddedMark)
        m_scanState.dateAddedMark = item->dateAddedMs;
    if (!item->relativePath.isEmpty()) {
        const QString digest = shaHex(item->bytes);
        m_scanState.rememberIdentity(item->folderRoot, item->relativePath, item->byteSize,
                                     item->mtimeMs, digest);
    }
    m_scanState.save(scanStatePath());
    for (int i = m_proposals.size() - 1; i >= 0; --i) {
        if (m_proposals.at(i).itemId == itemId
            || m_proposals.at(i).groupMemberIds.contains(itemId)) {
            m_proposals[i].groupMemberIds.removeAll(itemId);
            if (m_proposals.at(i).itemId == itemId || m_proposals.at(i).suggestedId == itemId)
                m_proposals.removeAt(i);
        }
    }
    for (int i = m_offered.size() - 1; i >= 0; --i) {
        if (m_offered.at(i).itemId == itemId)
            m_offered.removeAt(i);
    }
    refreshRecent();
}

void CaptureController::skipScan(const QString &itemId)
{
    for (int i = m_proposals.size() - 1; i >= 0; --i) {
        if (m_proposals.at(i).itemId == itemId
            || m_proposals.at(i).suggestedId == itemId)
            m_proposals.removeAt(i);
    }
    for (int i = m_offered.size() - 1; i >= 0; --i) {
        if (m_offered.at(i).itemId == itemId)
            m_offered.removeAt(i);
    }
}

void CaptureController::onPicked(const QVector<PickedMedia> &items)
{
    if (!m_index || !m_storage || !m_clock)
        return;
    if (refuseIfFull(false))
        return;
    MediaImport importer(capturesRoot(), m_index, m_storage, m_clock, m_platform);
    importer.setDayStamp(m_day);
    const QVector<CaptureRecord> vis = m_index->listVisible();
    if (!vis.isEmpty())
        importer.setJoinScope(vis.last().scopeKind, vis.last().scopeId);
    const MediaImport::Outcome out = importer.importPicked(items);
    if (out.imported > 0) {
        if (!m_firstUseDone) {
            markFirstUseDone();
            setToast(QStringLiteral("Saved to you only."));
        } else {
            setToast(QStringLiteral("Photo saved"));
        }
    } else if (out.duplicates > 0) {
        setToast(QStringLiteral("Already imported"));
    } else if (!out.toast.isEmpty()) {
        setToast(out.toast);
    }
    refreshRecent();
}

void CaptureController::drain()
{
    const QString email = qEnvironmentVariable("TP_MEMORIES_EMAIL").trimmed();
    const QString password = qEnvironmentVariable("TP_MEMORIES_PASSWORD");
    if (email.isEmpty() || password.isEmpty())
        return;
    if (email == QLatin1String("artwork-client@tripplanner.local"))
        return;
    Q_UNUSED(password);
}

void CaptureController::setDayStamp(const DayStamp &stamp)
{
    m_day = stamp;
    // In-app takes never treat a self-written EXIF tag as a source.
    if (m_day.offsetSource == QLatin1String("exif") || m_day.offsetSource.isEmpty()) {
        const DayStamp resolved = resolveDayOffset(QJsonObject());
        m_day.shipOffsetMin = resolved.shipOffsetMin;
        m_day.offsetSource = resolved.offsetSource;
    }
}

void CaptureController::setSources(MediaSource *media, ClockSource *clock,
                                   LocationSource *location, StorageSource *storage)
{
    m_media = media;
    m_clock = clock;
    m_location = location;
    m_storage = storage;
}

void CaptureController::setIndex(CaptureIndex *index)
{
    m_index = index;
    refreshRecent();
}

void CaptureController::setPlatform(const IPlatformServices *platform)
{
    m_platform = platform;
}

void CaptureController::setAppDataRoot(const QString &root)
{
    m_appDataRoot = root;
    loadAppState();
}

bool CaptureController::refuseIfFull(bool forVideo)
{
    if (m_storage->freeBytes() < kMinFree) {
        setState(QStringLiteral("full"));
        setToast(QStringLiteral("Storage is low"));
        return true;
    }
    if (forVideo) {
        const qint64 budget = (m_quality == QLatin1String("standard"))
            ? kStandardBudget
            : kSmoothBudget;
        if (m_storage->freeBytes() < budget + kVideoPad) {
            setState(QStringLiteral("full"));
            setToast(QStringLiteral("Storage is low"));
            return true;
        }
    }
    return false;
}

void CaptureController::warnIfTight()
{
    const qint64 free = m_storage->freeBytes();
    const qint64 used = m_storage->usedBytes();
    const qint64 total = used + free;
    if (total > 0 && used * 100 >= total * 80)
        setToast(QStringLiteral("Storage is low"));
}

bool CaptureController::finishTake(const QString &kind)
{
    const bool stayPreview = m_cameraOpen && kind != QLatin1String("voice");
    setState(QStringLiteral("saving"));

    QByteArray bytes;
    if (kind == QLatin1String("photo"))
        bytes = m_media->takePhoto();
    else
        bytes = m_media->stop();
    if (bytes.isEmpty()) {
        m_voiceLocked = false;
        m_activeKind.clear();
        setState(stayPreview ? QStringLiteral("preview") : QStringLiteral("idle"));
        return false;
    }

    CaptureRecord row;
    row.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    row.kind = kind;
    row.source = QStringLiteral("app_capture");
    row.backup = QStringLiteral("local_only");
    row.caption.clear();
    row.transcript.clear();
    row.screened = false;
    row.screenState = QStringLiteral("unscreened");
    row.reviewState = QStringLiteral("kept");
    row.scopeKind = QStringLiteral("personal");
    row.mime = mimeForKind(kind);
    row.bytes = bytes.size();
    row.sha256 = shaHex(bytes);
    if (m_platform)
        row.deviceLocalId = m_platform->deviceId();
    row.dayDate = m_day.date;
    row.dayId = m_day.dayId;
    // port_at is a clock field. The visible port name is a place, not a clock.
    row.placeName = m_day.portName;
    row.occasionId = m_day.occasionId;

    ClockInput in;
    in.utc = m_clock->utcNow();
    in.wall = m_clock->wallNow();
    in.dayOffsetMin = m_day.shipOffsetMin;
    in.offsetSource = m_day.offsetSource;
    const ClockStamp stamp = stampClock(in);
    row.wallAt = stamp.wallAt;
    row.shipAt = stamp.shipAt;
    row.shipOffsetMin = m_day.shipOffsetMin;
    row.clockConfidence = stamp.confidence;
    row.offsetSource = stamp.source;

    if (m_location) {
        const LocationFix fix = m_location->current();
        if (fix.valid && fix.ageS <= 120) {
            row.hasCoords = true;
            row.lat = fix.lat;
            row.lon = fix.lon;
            row.fixAccuracyM = fix.accuracyM;
        }
    }

    QString folder = row.dayDate;
    if (!kDayFolder.match(folder).hasMatch())
        folder = m_clock->wallNow().date().toString(QStringLiteral("yyyy-MM-dd"));
    row.path = folder + QLatin1Char('/') + row.id + extForKind(kind);
    if (kind == QLatin1String("voice") || kind == QLatin1String("video"))
        row.durationMs = m_media->durationMs();

    const QString abs = QDir(capturesRoot()).filePath(row.path);
    if (!writeMedia(abs, bytes)) {
        m_voiceLocked = false;
        m_activeKind.clear();
        setState(stayPreview ? QStringLiteral("preview") : QStringLiteral("idle"));
        return false;
    }

    if (kind == QLatin1String("video")) {
        const QByteArray poster = m_media->posterJpeg();
        if (!poster.isEmpty()) {
            row.poster = folder + QLatin1Char('/') + row.id
                + QStringLiteral(".poster.jpg");
            if (!writeMedia(QDir(capturesRoot()).filePath(row.poster), poster))
                row.poster.clear();
        }
    }

    if (!m_index->append(row)) {
        QFile::remove(abs);
        if (!row.poster.isEmpty())
            QFile::remove(QDir(capturesRoot()).filePath(row.poster));
        m_voiceLocked = false;
        m_activeKind.clear();
        setState(stayPreview ? QStringLiteral("preview") : QStringLiteral("idle"));
        return false;
    }

    ClockObservation obs;
    obs.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    obs.entryId = row.id;
    obs.deviceLocalId = row.deviceLocalId;
    obs.dayDate = row.dayDate;
    obs.detectedOffsetMin = stamp.detectedOffsetMin;
    obs.confidence = stamp.confidence;
    obs.source = stamp.source;
    obs.observedAt = in.utc;
    m_index->appendClock(obs);
    writeAnchorFromNow();

    // A live listen cannot consume the saved file. Android has no file-in API.
    if (kind == QLatin1String("voice") && m_speech)
        Q_UNUSED(m_speech);

    const bool hitCap = (kind != QLatin1String("photo"))
        && m_media->durationMs() >= kClipCapS * 1000;
    if (!m_firstUseDone) {
        markFirstUseDone();
        setToast(QStringLiteral("Saved to you only."));
    } else if (hitCap) {
        setToast(QStringLiteral("Clip limit 3 min"));
    } else if (kind == QLatin1String("voice")) {
        setToast(QStringLiteral("Voice saved"));
    } else if (kind == QLatin1String("video")) {
        setToast(QStringLiteral("Video saved"));
    } else {
        setToast(QStringLiteral("Photo saved"));
    }

    m_voiceLocked = false;
    m_activeKind.clear();
    refreshRecent();
    setState(stayPreview ? QStringLiteral("preview") : QStringLiteral("idle"));
    return true;
}

bool CaptureController::writeMedia(const QString &abs, const QByteArray &bytes) const
{
    // An empty root would create captures/ in the process working directory.
    if (m_appDataRoot.isEmpty())
        return false;
    if (!QDir().mkpath(QFileInfo(abs).absolutePath()))
        return false;
    QFile f(abs);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = f.write(bytes) == bytes.size() && f.flush();
    f.close();
    if (!ok)
        QFile::remove(abs);
    return ok;
}

void CaptureController::markFirstUseDone()
{
    m_firstUseDone = true;
    saveAppState();
}

void CaptureController::loadAppState()
{
    m_firstUseDone = false;
    QFile f(appStatePath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    m_firstUseDone = obj.value(QStringLiteral("first_use_done")).toBool();
}

void CaptureController::saveAppState() const
{
    if (!QDir().mkpath(m_appDataRoot))
        return;
    QJsonObject obj;
    obj.insert(QStringLiteral("first_use_done"), m_firstUseDone);
    QFile f(appStatePath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void CaptureController::refreshRecent()
{
    if (!m_index) {
        m_recent->setRows({});
        return;
    }
    QVector<CaptureRecord> rows = m_index->listVisible();
    std::reverse(rows.begin(), rows.end());
    m_recent->setRows(rows);
}

void CaptureController::setToast(const QString &text)
{
    // Same text on a later take must still flash. Empty-to-empty is the no-op.
    if (text.isEmpty() && m_toast.isEmpty())
        return;
    m_toast = text;
    emit toastChanged();
}

void CaptureController::setState(const QString &state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
    emit levelChanged();
    emit clipRemainSChanged();
    if (m_state == QLatin1String("recording"))
        startLevelPoll();
    else
        stopLevelPoll();
}

void CaptureController::startLevelPoll()
{
    m_lastLevel = level();
    m_levelPoll->start();
}

void CaptureController::stopLevelPoll()
{
    m_levelPoll->stop();
    m_lastLevel = 0;
}

void CaptureController::pollLevel()
{
    const double now = level();
    if (now == m_lastLevel)
        return;
    m_lastLevel = now;
    emit levelChanged();
}

QString CaptureController::appStatePath() const
{
    return QDir(m_appDataRoot).filePath(QStringLiteral("app_state.json"));
}

QStringList CaptureController::shortlistDayIds() const
{
    QStringList out;
    for (const ShortlistCandidate &c : m_shortlist.chips)
        out.append(c.dayId.isEmpty() ? c.dayDate : c.dayId);
    return out;
}

void CaptureController::setConfirmations(const QVector<Confirmation> &pins)
{
    m_confirmations = pins;
}

QVector<NeighbourBound> CaptureController::neighboursFromState() const
{
    QVector<NeighbourBound> out;
    if (m_index) {
        for (const CaptureRecord &row : m_index->listVisible()) {
            if (row.dayDate.isEmpty())
                continue;
            NeighbourBound n;
            n.itemId = row.id;
            n.dayDate = row.dayDate;
            n.dayId = row.dayId;
            n.deviceId = row.deviceLocalId;
            if (row.generationAdded <= 0)
                continue;
            n.generationAdded = row.generationAdded;
            n.folderRoot = row.folderRoot;
            n.cameraWritten = row.importRoute.isEmpty();
            n.placed = true;
            out.append(n);
        }
    }
    for (const LibraryItem &item : m_offered) {
        QString dayDate;
        QString dayId;
        for (const ScanProposal &p : m_proposals) {
            if (p.itemId == item.itemId && !p.dayDate.isEmpty()) {
                dayDate = p.dayDate;
                dayId = p.dayDate;
                break;
            }
        }
        if (dayDate.isEmpty() || item.generationAdded <= 0)
            continue;
        NeighbourBound n;
        n.itemId = item.itemId;
        n.generationAdded = item.generationAdded;
        n.dayDate = dayDate;
        n.dayId = dayId;
        n.deviceId = m_platform ? m_platform->deviceId() : QString();
        n.folderRoot = item.folderRoot;
        n.cameraWritten = true;
        n.placed = true;
        out.append(n);
    }
    return out;
}

QVector<GpsPhoto> CaptureController::gpsFromState() const
{
    QVector<GpsPhoto> out;
    const QString boot = m_platform ? m_platform->bootId() : QString();
    for (const LibraryItem &item : m_offered) {
        if (item.instant.gpsDateStamp.isEmpty() || item.instant.gpsTimeStamp.isEmpty())
            continue;
        const InstantFacts f = resolveInstant(item.instant);
        if (!f.utc.isValid())
            continue;
        GpsPhoto g;
        g.bootId = boot;
        g.wallMs = item.dateTakenMs > 0 ? item.dateTakenMs : item.mtimeMs;
        g.gpsUtcMs = f.utc.toMSecsSinceEpoch();
        out.append(g);
    }
    return out;
}

void CaptureController::rankNeedsDay(const InstantInput &tags, qint64 itemWallMs,
                                     const QString &itemId)
{
    ShortlistInput in;
    in.item.tags = tags;
    in.item.facts = resolveInstant(tags, m_days);
    in.item.itemWallMs = itemWallMs;
    in.item.itemId = itemId;
    in.item.cameraWritten = true;
    if (m_platform)
        in.item.deviceId = m_platform->deviceId();
    if (const LibraryItem *lib = offeredItem(itemId)) {
        in.item.generationAdded = lib->generationAdded;
        in.item.folderRoot = lib->folderRoot;
    } else if (m_index && !itemId.isEmpty()) {
        const CaptureRecord row = m_index->get(itemId);
        if (row.generationAdded > 0) {
            in.item.generationAdded = row.generationAdded;
            in.item.folderRoot = row.folderRoot;
        }
    }
    in.days = m_days;
    if (m_index)
        in.anchors = m_index->anchors();
    in.neighbours = neighboursFromState();
    in.gpsPhotos = gpsFromState();
    in.confirmations = m_confirmations;
    m_shortlist = rankDays(in);
    emit shortlistChanged();
}

void CaptureController::writeAnchorFromNow()
{
    if (!m_index || !m_platform || !m_clock)
        return;
    AnchorWriteInput in;
    in.bootId = m_platform->bootId();
    in.monoMs = m_platform->monotonicElapsedMs();
    if (in.monoMs < 0)
        return;
    in.wallMs = m_clock->wallNow().toMSecsSinceEpoch();
    in.tzOffsetMin = m_clock->wallNow().offsetFromUtc() / 60;
    in.shipOffsetMin = m_day.shipOffsetMin;
    in.hasShipOffset = m_day.offsetSource == QLatin1String("day_field");
    in.trustedSource = QStringLiteral("none");
    const LocationFix fix = m_location ? m_location->current() : LocationFix{};
    if (fix.valid && fix.timestampMs != 0) {
        in.trustedMs = fix.timestampMs;
        in.trustedSource = QStringLiteral("gnss");
    }
    m_index->appendAnchor(makeAnchor(in));
}

QString CaptureController::capturesRoot() const
{
    return QDir(m_appDataRoot).filePath(QStringLiteral("captures"));
}
