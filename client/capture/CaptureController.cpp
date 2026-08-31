#include "capture/CaptureController.h"

#include "JsonFileStore.h"
#include "capture/CaptureHash.h"
#include "capture/CaptureStorage.h"
#include "capture/ClockAnchor.h"
#include "capture/DayShortlist.h"
#include "faces/FaceIndex.h"
#include "speech/ISpeechController.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

namespace {

QString g_productionRoot;

const QString kIdle = QStringLiteral("idle");
const QString kRecording = QStringLiteral("recording");
const QString kPreview = QStringLiteral("preview");
const QString kSaving = QStringLiteral("saving");
const QString kDenied = QStringLiteral("denied");
const QString kFull = QStringLiteral("full");
const QString kVoice = QStringLiteral("voice");
const QString kPhoto = QStringLiteral("photo");
const QString kVideo = QStringLiteral("video");

QString extFor(const QString &kind)
{
    if (kind == kVoice)
        return QStringLiteral(".m4a");
    if (kind == kVideo)
        return QStringLiteral(".mp4");
    return QStringLiteral(".jpg");
}

QString mimeFor(const QString &kind)
{
    if (kind == kVoice)
        return QStringLiteral("audio/mp4");
    if (kind == kVideo)
        return QStringLiteral("video/mp4");
    return QStringLiteral("image/jpeg");
}

NeedsDayItem offerToNeedsItem(const ScanOffer &o, const QString &device)
{
    NeedsDayItem item;
    item.id = o.key;
    const qint64 utc = o.instant.utc.toMSecsSinceEpoch();
    item.utcMs = utc;
    item.offsetSource = o.instant.offsetSource;
    item.mediaRung = o.instant.rung;
    item.selfDating = o.instant.rung.startsWith(QLatin1Char('A'))
        && o.instant.rung != QLatin1String("A3")
        && o.instant.rung != QLatin1String("A4");
    item.generationAdded = o.item.generationAdded;
    item.deviceLocalId = device;
    item.cameraWritten = true;
    item.directory = QFileInfo(o.item.relativePath).path();
    item.hasGps = o.instant.rung == QLatin1String("A2");
    item.gpsUtcMs = item.hasGps ? utc : 0;
    const qint64 altMs = o.instant.hasAlt ? o.instant.altUtc.toMSecsSinceEpoch() : 0;
    item.wallMs = item.hasGps
        ? gpsSessionWallMs(utc, o.item.dateTakenMs, altMs, o.instant.hasAlt)
        : (o.item.dateTakenMs > 0 ? o.item.dateTakenMs : utc);
    return item;
}

} // namespace

CaptureRecentModel::CaptureRecentModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void CaptureRecentModel::setRows(const QVector<CaptureRecord> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int CaptureRecentModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant CaptureRecentModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.model() != this
        || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();
    const CaptureRecord &row = m_rows.at(index.row());
    switch (role) {
    case KindRole:
        return row.kind;
    case PathRole:
        return row.path;
    case WallAtRole:
        return row.wallAt;
    case IdRole:
        return row.id;
    case DayDateRole:
        return row.dayDate;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> CaptureRecentModel::roleNames() const
{
    return {
        {KindRole, "kind"},
        {PathRole, "path"},
        {WallAtRole, "wallAt"},
        {IdRole, "id"},
        {DayDateRole, "dayDate"},
    };
}

CaptureController::CaptureController(QObject *parent)
    : QObject(parent)
    , m_recent(this)
{
    m_tick.setInterval(50);
    connect(&m_tick, &QTimer::timeout, this, &CaptureController::onCaptureTick);
}

CaptureController *CaptureController::instance()
{
    static CaptureController *const cap = new CaptureController(nullptr);
    return cap;
}

CaptureController *CaptureController::create(QQmlEngine *, QJSEngine *)
{
    CaptureController *cap = instance();
    cap->wireProduction();
    QQmlEngine::setObjectOwnership(cap, QQmlEngine::CppOwnership);
    return cap;
}

void CaptureController::setProductionRootForTest(const QString &root)
{
    g_productionRoot = root;
}

QString CaptureController::backLabel() const
{
    return QStringLiteral("Back");
}

bool CaptureController::importOpen() const
{
    return m_importOpen;
}

QString CaptureController::shortlistConfidence() const
{
    return m_shortlistConfidence;
}

QString CaptureController::shortlistReason() const
{
    return m_shortlistReason;
}

QString CaptureController::useForNext7() const
{
    return QStringLiteral("Use for the next 7 items");
}

QStringList CaptureController::shortlistChips() const
{
    return m_shortlistChips;
}

int CaptureController::shortlistChipCount() const
{
    return m_shortlistChips.size();
}

QStringList CaptureController::shortlistPlainDays() const
{
    return m_shortlistPlainDays;
}

bool CaptureController::shortlistPreselected() const
{
    return m_shortlistPreselected;
}

void CaptureController::writeClockAnchor(const QString &trustedSource, qint64 trustedMs,
                                         qint64 uncertaintyMs)
{
    if (!m_index)
        return;
    IPlatformServices *p = m_platform ? m_platform : stubPlatformServices();
    const QDateTime wall = m_clock ? m_clock->wallNow() : QDateTime::currentDateTime();
    const ClockAnchor a = sampleAnchor(*p, wall.toMSecsSinceEpoch(),
                                       wall.offsetFromUtc() / 60, m_stamp.shipOffsetMin,
                                       trustedMs, trustedSource, uncertaintyMs);
    m_index->appendClock(clockFromAnchor(a));
}

void CaptureController::applyShortlist(const DayShortlist &sl)
{
    m_shortlistConfidence = sl.confidenceWord;
    m_shortlistReason = sl.reasonLine;
    m_shortlistChips.clear();
    for (const ShortlistChip &c : sl.chips)
        m_shortlistChips.append(c.dayDate);
    m_shortlistPlainDays = sl.plainDays;
    m_shortlistPreselected = sl.preselected;
    emit shortlistChanged();
}

void CaptureController::rankScanOffers(const QVector<ScanOffer> &offers)
{
    if (!m_index)
        return;
    QVector<NeighbourDay> placed;
    QVector<NeedsDayItem> session;
    const QString device = deviceId();
    for (const ScanOffer &o : offers) {
        session.append(offerToNeedsItem(o, device));
        if (o.bind.needsDay || o.bind.dayDate.isEmpty())
            continue;
        NeighbourDay n;
        n.generationAdded = o.item.generationAdded;
        n.dayDate = o.bind.dayDate;
        n.dayId = o.bind.dayId;
        n.deviceLocalId = device;
        n.cameraWritten = true;
        n.placed = true;
        n.directory = QFileInfo(o.item.relativePath).path();
        placed.append(n);
    }
    const QVector<ClockAnchor> ancs = anchorsFromClocks(m_index->listClocks());
    bool first = true;
    for (const ScanOffer &o : offers) {
        if (!o.bind.needsDay)
            continue;
        ShortlistInput in;
        in.item = offerToNeedsItem(o, device);
        in.anchors = ancs;
        in.trip = m_trip;
        in.neighbours = placed;
        in.sessionItems = session;
        in.scheduledJumpNights = escapeScheduledJumpNights();
        const DayShortlist sl = rankNeedsDay(in);
        if (first) {
            applyShortlist(sl);
            first = false;
        }
    }
}

void CaptureController::notePositionFix()
{
    if (!m_location || !m_location->coords().has_value())
        return;
    const qint64 wall = m_clock ? m_clock->utcNow().toMSecsSinceEpoch()
                                : QDateTime::currentDateTimeUtc().toMSecsSinceEpoch();
    writeClockAnchor(QStringLiteral("gnss"), m_location->fixTimestampMs() == 0
                                                 ? wall
                                                 : m_location->fixTimestampMs(),
                     250);
}

QString CaptureController::toast() const { return m_toast; }
QString CaptureController::state() const { return m_state; }
QString CaptureController::mode() const { return m_mode; }
QString CaptureController::quality() const { return m_quality; }
bool CaptureController::voiceLocked() const { return m_voiceLocked; }
bool CaptureController::cameraOpen() const { return m_cameraOpen; }
int CaptureController::clipRemainS() const { return m_clipRemainS; }

double CaptureController::level() const
{
    return m_media ? m_media->level() : 0;
}

QAbstractItemModel *CaptureController::recentModel() const
{
    return const_cast<CaptureRecentModel *>(&m_recent);
}

void CaptureController::setMode(const QString &mode)
{
    if (mode != kPhoto && mode != kVideo)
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
    if (m_media)
        m_media->setQuality(m_quality);
    emit qualityChanged();
}

void CaptureController::setDayStamp(const DayStamp &stamp)
{
    m_stamp = stamp;
}

void CaptureController::setSources(MediaSource *media, ClockSource *clock,
                                   LocationSource *location, StorageSource *storage)
{
    m_media = media;
    m_clock = clock;
    m_location = location;
    m_storage = storage;
}

void CaptureController::setProductionMedia(MediaSource *media)
{
    m_productionMedia = media;
    if (m_wired && media)
        m_media = media;
}

void CaptureController::setIndex(CaptureIndex *index)
{
    m_index = index;
    refreshRecent();
}

void CaptureController::setFaceIndex(FaceIndex *index)
{
    m_faceIndex = index;
}

void CaptureController::setSpeech(ISpeechController *speech)
{
    if (m_speech)
        disconnect(m_speech, nullptr, this, nullptr);
    m_speech = speech;
    if (!m_speech)
        return;
    connect(m_speech, &ISpeechController::recognized,
            this, &CaptureController::onSpeechRecognized);
    connect(m_speech, &ISpeechController::error,
            this, &CaptureController::onSpeechError);
}

void CaptureController::indexIdle()
{
    if (!m_faceIndex || !m_index)
        return;
    const QVector<CaptureRecord> rows = m_index->listVisible();
    for (const CaptureRecord &row : rows) {
        QString rel = row.path;
        if (row.kind == kVideo)
            rel = row.poster;
        if (rel.isEmpty())
            continue;
        if (row.kind != kPhoto && row.kind != kVideo)
            continue;
        QFile file(QDir(m_mediaRoot).filePath(rel));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        m_faceIndex->indexIdle(file.readAll(), row.id);
    }
}

void CaptureController::setAppStatePath(const QString &path)
{
    m_appStatePath = path;
}

void CaptureController::setMediaRoot(const QString &root)
{
    m_mediaRoot = root;
}

void CaptureController::setPlatform(IPlatformServices *platform)
{
    m_platform = platform;
}

void CaptureController::setPicker(PhotoPicker *picker)
{
    m_picker = picker;
    if (m_picker) {
        m_picker->setDeliver(
            [this](const QVector<PickedPhoto> &photos) { applyImport(photos); });
    }
}

void CaptureController::setScanner(LibraryScanner *scanner)
{
    m_scanner = scanner;
}

void CaptureController::setScanState(ScanState *state)
{
    m_scanState = state;
}

void CaptureController::setTripWindow(const TripWindow &trip)
{
    m_trip = trip;
}

void CaptureController::setEye(EyeState *eye)
{
    m_eye = eye;
}

void CaptureController::scanOnOpen()
{
    writeClockAnchor(QStringLiteral("none"), 0, 0);
    if (!m_scanner || !m_scanState)
        return;
    LibraryScan scan;
    scan.setScanner(m_scanner);
    scan.setState(m_scanState);
    scan.setIndex(m_index);
    scan.setMediaRoot(m_mediaRoot);
    scan.setPlatform(m_platform);
    scan.setStorage(m_storage);
    scan.setClock(m_clock);
    scan.setTrip(m_trip);
    scan.setEye(m_eye);
    const ScanGateResult gate = scan.open();
    if (gate.toast)
        setToast(QStringLiteral("Pick photos yourself."));
    rankScanOffers(scan.offers());
}

void CaptureController::setToast(const QString &text)
{
    m_toast = text;
    emit toastChanged();
}

void CaptureController::setState(const QString &state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}

QString CaptureController::deviceId() const
{
    if (m_platform)
        return m_platform->deviceId();
    return stubPlatformServices()->deviceId();
}

bool CaptureController::firstUseDone() const
{
    if (m_appStatePath.isEmpty())
        return false;
    QJsonObject body;
    if (!JsonFileStore::read(m_appStatePath, &body))
        return false;
    return body.value(QStringLiteral("first_use_done")).toBool();
}

void CaptureController::persistFirstUse()
{
    if (m_appStatePath.isEmpty())
        return;
    QJsonObject body;
    body.insert(QStringLiteral("first_use_done"), true);
    JsonFileStore::write(m_appStatePath, body);
}

bool CaptureController::storageRefused(qint64 bytes)
{
    if (m_storage && !m_storage->canAccept(bytes)) {
        setState(kFull);
        setToast(QStringLiteral("Storage is low"));
        return true;
    }
    return false;
}

bool CaptureController::storageRefusedVideo()
{
    if (m_storage && !m_storage->canAcceptVideo(m_quality)) {
        setState(kFull);
        setToast(QStringLiteral("Storage is low"));
        return true;
    }
    return false;
}

void CaptureController::warnStorageIfNeeded()
{
    if (m_storage && m_storage->shouldWarn())
        setToast(QStringLiteral("Storage is low"));
}

void CaptureController::refreshRecent()
{
    QVector<CaptureRecord> rows;
    if (m_index)
        rows = m_index->listVisible();
    std::reverse(rows.begin(), rows.end());
    m_recent.setRows(rows);
}

void CaptureController::wireProduction()
{
    if (m_wired)
        return;
    m_wired = true;
    const QString fallback =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString root = g_productionRoot.isEmpty() ? fallback : g_productionRoot;
    setAppStatePath(QDir(root).filePath(QStringLiteral("app_state.json")));
    const QString captures = QDir(root).filePath(QStringLiteral("captures"));
    setMediaRoot(captures);
    setPlatform(stubPlatformServices());
    static FileCaptureIndex idx(captures, *stubPlatformServices());
    setIndex(&idx);
    static FakeMediaSource media;
    static SystemClockSource clock;
    static FakeLocationSource location;
    static CaptureStorage storage;
    storage.setRoot(captures);
    MediaSource *chosen = m_productionMedia ? m_productionMedia : &media;
    setSources(chosen, &clock, &location, &storage);
}

bool CaptureController::commitTake(const QString &kind, const MediaTake &take)
{
    const bool videoPath = kind == kVideo && !take.tempPath.isEmpty();
    if ((!videoPath && take.bytes.isEmpty()) || !m_index || m_mediaRoot.isEmpty())
        return false;

    qint64 size = take.bytes.size();
    QString sha;
    QString srcPath;
    QByteArray bytes = take.bytes;
    if (videoPath) {
        const QFileInfo info(take.tempPath);
        size = info.size();
        sha = sha256File(take.tempPath);
        if (!info.exists() || size <= 0 || sha.isEmpty()) {
            QFile::remove(take.tempPath);
            return false;
        }
        srcPath = take.tempPath;
        bytes.clear();
    } else {
        sha = sha256Hex(take.bytes);
    }
    if (storageRefused(size)) {
        if (!srcPath.isEmpty())
            QFile::remove(srcPath);
        return false;
    }

    const QDateTime utc =
        m_clock ? m_clock->utcNow() : QDateTime::currentDateTimeUtc();
    const QDateTime wall =
        m_clock ? m_clock->wallNow() : QDateTime::currentDateTime();
    ClockInput in;
    in.utc = utc;
    in.wall = wall;
    in.dayOffsetMin = m_stamp.shipOffsetMin.value_or(0);
    in.offsetSource = m_stamp.offsetSource;
    const ClockStamp stamped = stamp(in);

    CaptureRecord row;
    row.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    row.kind = kind;
    row.source = QStringLiteral("app_capture");
    row.mime = mimeFor(kind);
    row.bytes = size;
    row.sha256 = sha;
    row.wallAt = wall.toString(Qt::ISODate);
    row.shipAt = stamped.shipAt.toUTC().toString(Qt::ISODate);
    row.dayDate = m_stamp.date;
    row.dayId = m_stamp.dayId;
    row.occasionId = m_stamp.occasionId;
    row.shipOffsetMin = m_stamp.shipOffsetMin.value_or(0);
    row.clockConfidence = stamped.confidence;
    row.offsetSource = stamped.source;
    row.deviceLocalId = deviceId();
    row.scopeKind = QStringLiteral("personal");
    row.backup = QStringLiteral("local_only");
    row.screened = false;
    row.screenState = QStringLiteral("unscreened");
    row.reviewState = QStringLiteral("kept");
    if (m_location) {
        row.coords = m_location->coords();
        row.fixAccuracyM = m_location->accuracyM();
        row.placeName = m_location->placeName();
    }

    QString folder = m_stamp.date;
    if (folder.isEmpty()) {
        folder = wall.isValid() ? wall.date().toString(Qt::ISODate)
                                : QStringLiteral("undated");
    }
    row.path = folder + QLatin1Char('/') + row.id + extFor(kind);
    QByteArray poster;
    if (kind == kVideo) {
        row.durationMs = take.durationMs;
        if (row.durationMs > 180000)
            row.durationMs = 180000;
        if (row.durationMs < 0)
            row.durationMs = 0;
        poster = take.poster;
        if (!poster.isEmpty()) {
            row.poster = folder + QLatin1Char('/') + row.id
                + QStringLiteral(".poster.jpg");
        }
    }

    ClockObservation obs;
    obs.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    obs.entryId = row.id;
    obs.deviceLocalId = row.deviceLocalId;
    obs.dayDate = row.dayDate;
    obs.detectedOffsetMin = stamped.detectedOffsetMin;
    obs.confidence = stamped.confidence;
    obs.source = stamped.source;
    obs.observedAt = row.wallAt;
    if (!m_index->commitFile(row, bytes, poster, srcPath, obs))
        return false;
    writeClockAnchor(QStringLiteral("none"), 0, 0);

    const bool first = !firstUseDone();
    persistFirstUse();
    if (first)
        setToast(QStringLiteral("Saved to you only."));
    else if (kind == kVideo && (take.clipCapped || m_clipAutoStopped))
        setToast(QStringLiteral("Clip limit 3 min"));
    else if (kind == kVoice)
        setToast(QStringLiteral("Voice saved"));
    else if (kind == kPhoto)
        setToast(QStringLiteral("Photo saved"));
    else
        setToast(QStringLiteral("Video saved"));

    refreshRecent();
    if (kind == kVoice)
        requestTranscript(row.id, row.path);
    return true;
}

void CaptureController::requestTranscript(const QString &id, const QString &path)
{
    if (!m_speech || !m_speech->available())
        return;
    if (m_speech->listening() || !m_pendingTranscriptId.isEmpty())
        return;
    if (!m_speech->tryAcquire(QStringLiteral("capture")))
        return;
    m_pendingTranscriptId = id;
    m_speech->startListeningWithPrompt(path);
}

void CaptureController::onSpeechRecognized(const QString &text)
{
    const QString id = m_pendingTranscriptId;
    m_pendingTranscriptId.clear();
    if (m_speech)
        m_speech->release(QStringLiteral("capture"));
    const QString trimmed = text.trimmed();
    if (id.isEmpty() || trimmed.isEmpty() || !m_index)
        return;
    m_index->setTranscript(id, trimmed);
}

void CaptureController::onSpeechError(const QString &)
{
    m_pendingTranscriptId.clear();
    if (m_speech)
        m_speech->release(QStringLiteral("capture"));
}

void CaptureController::startVoice()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (storageRefused(1))
        return;
    warnStorageIfNeeded();
    if (!m_media || !m_media->permitted(MediaKind::Voice)
        || !m_media->start(MediaKind::Voice)) {
        setState(kDenied);
        setToast(QStringLiteral("Need the mic"));
        return;
    }
    m_voiceLocked = false;
    m_emittedLevel = level();
    setState(kRecording);
    emit levelChanged();
    m_tick.start();
    if (firstUseDone())
        setToast(QStringLiteral("Recording"));
}

void CaptureController::stopVoice()
{
    if (m_state != kRecording)
        return;
    MediaTake take;
    const bool done = m_media && m_media->stop(&take);
    m_voiceLocked = false;
    m_saveKind = kVoice;
    m_afterSave = kIdle;
    setState(kSaving);
    m_saveTicks = 0;
    if (!done && m_media && m_media->pendingStop())
        return;
    finishHarvest(take);
}

void CaptureController::onCaptureTick()
{
    if (m_state == kRecording) {
        const double now = level();
        if (now != m_emittedLevel) {
            m_emittedLevel = now;
            emit levelChanged();
        }
        if (m_clipRemainS > 0 && m_media) {
            const MediaTake s = m_media->sample();
            const int remain = qMax(0, 180 - s.durationMs / 1000);
            if (remain != m_clipRemainS) {
                m_clipRemainS = remain;
                emit clipRemainSChanged();
            }
            if (remain <= 0) {
                m_clipAutoStopped = true;
                stopVideo();
                return;
            }
        }
        return;
    }
    if (m_state != kSaving)
        return;
    if (m_media && m_media->pendingStop()) {
        ++m_saveTicks;
        if (m_saveTicks < 300)
            return;
        m_media->abort();
        finishHarvest({});
        return;
    }
    MediaTake take;
    if (m_media)
        m_media->takePending(&take);
    finishHarvest(take);
}

void CaptureController::finishHarvest(const MediaTake &take)
{
    m_tick.stop();
    const QString kind = m_saveKind.isEmpty() ? kVoice : m_saveKind;
    const bool cameraKind = kind == kPhoto || kind == kVideo;
    const QString back = cameraKind ? m_afterSave : kIdle;
    const bool empty = take.bytes.isEmpty() && take.tempPath.isEmpty();
    if (empty) {
        if (cameraKind && m_cameraOpen)
            setState(kPreview);
        else
            setState(kDenied);
        setToast(cameraKind ? QStringLiteral("Need the camera")
                            : QStringLiteral("Need the mic"));
        return;
    }
    if (!commitTake(kind, take)) {
        if (m_state == kSaving)
            setState(back.isEmpty() ? kIdle : back);
        return;
    }
    setState(back.isEmpty() ? kIdle : back);
}

void CaptureController::lockVoice()
{
    if (m_state != kRecording)
        return;
    if (m_voiceLocked)
        return;
    m_voiceLocked = true;
    emit stateChanged();
}

void CaptureController::openCamera()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (m_media && !m_media->permitted(MediaKind::Photo)) {
        setState(kDenied);
        setToast(QStringLiteral("Need the camera"));
        return;
    }
    if (m_media)
        m_media->start(MediaKind::Photo);
    m_cameraOpen = true;
    setState(kPreview);
}

void CaptureController::closeCamera()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (m_media) {
        m_media->setVideoOutput(nullptr);
        m_media->stop(nullptr);
    }
    m_cameraOpen = false;
    setState(kIdle);
}

void CaptureController::setVideoOutput(QObject *output)
{
    if (m_media)
        m_media->setVideoOutput(output);
}

void CaptureController::takePhoto()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (storageRefused(1))
        return;
    warnStorageIfNeeded();
    if (!m_media || !m_media->permitted(MediaKind::Photo)) {
        setState(kDenied);
        setToast(QStringLiteral("Need the camera"));
        return;
    }
    m_saveKind = kPhoto;
    m_afterSave = m_state == kPreview ? kPreview : kIdle;
    MediaTake take;
    if (!m_media->captureStill(&take)) {
        if (m_media->pendingStop()) {
            setState(kSaving);
            m_saveTicks = 0;
            m_tick.start();
            return;
        }
        setState(kDenied);
        setToast(QStringLiteral("Need the camera"));
        return;
    }
    setState(kSaving);
    if (!commitTake(kPhoto, take)) {
        if (m_state == kSaving)
            setState(m_afterSave.isEmpty() ? kIdle : m_afterSave);
        return;
    }
    setState(m_afterSave.isEmpty() ? kIdle : m_afterSave);
}

void CaptureController::startVideo()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (storageRefusedVideo())
        return;
    warnStorageIfNeeded();
    if (m_media)
        m_media->setQuality(m_quality);
    if (!m_media || !m_media->permitted(MediaKind::Video)
        || !m_media->start(MediaKind::Video)) {
        setToast(QStringLiteral("Need the camera"));
        if (m_state != kPreview)
            setState(kDenied);
        return;
    }
    m_clipRemainS = 180;
    m_clipAutoStopped = false;
    emit clipRemainSChanged();
    setState(kRecording);
    m_tick.start();
}

void CaptureController::stopVideo()
{
    if (m_state != kRecording)
        return;
    MediaTake take;
    const bool done = m_media && m_media->stop(&take);
    m_saveKind = kVideo;
    m_afterSave = m_cameraOpen ? kPreview : kIdle;
    setState(kSaving);
    m_saveTicks = 0;
    m_clipRemainS = 0;
    emit clipRemainSChanged();
    if (!done && m_media && m_media->pendingStop())
        return;
    finishHarvest(take);
}

void CaptureController::drain()
{
    const QByteArray email = qgetenv("TP_MEMORIES_EMAIL");
    if (email.isEmpty()
        || email == QByteArrayLiteral("artwork-client@tripplanner.local")
        || !qgetenv("TP_ARTWORK_EMAIL").isEmpty())
        return;
}

void CaptureController::openImport()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (m_importOpen)
        return;
    m_importOpen = true;
    emit importOpenChanged();
}

void CaptureController::closeImport()
{
    if (!m_importOpen)
        return;
    m_importOpen = false;
    emit importOpenChanged();
}

void CaptureController::importPhotos()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (!m_picker)
        return;
    applyImport(m_picker->pick());
}

void CaptureController::applyImport(const QVector<PickedPhoto> &photos)
{
    if (photos.isEmpty())
        return;
    MediaImport importer;
    importer.setIndex(m_index);
    importer.setStorage(m_storage);
    importer.setClock(m_clock);
    importer.setPlatform(m_platform);
    importer.setMediaRoot(m_mediaRoot);
    importer.setDayStamp(m_stamp);
    const ImportResult result = importer.ingest(photos);
    if (result.added > 0 || result.duplicates > 0)
        refreshRecent();
    if (result.storageFull) {
        setState(kFull);
        setToast(QStringLiteral("Storage is low"));
        return;
    }
    if (result.added == 0) {
        if (result.duplicates > 0)
            setToast(QStringLiteral("Already imported"));
        else if (result.trashDuplicates > 0)
            setToast(QString());
        return;
    }
    const bool first = !firstUseDone();
    persistFirstUse();
    if (first)
        setToast(QStringLiteral("Saved to you only."));
    else
        setToast(QStringLiteral("Photo saved"));
}
