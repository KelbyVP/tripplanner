#include "capture/CaptureSession.h"

#include "JsonFileStore.h"
#include "capture/CaptureHash.h"
#include "capture/ClockAnchor.h"
#include "faces/FaceIndex.h"
#include "speech/ISpeechController.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QUuid>

#include <algorithm>

namespace {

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

CaptureSession::CaptureSession(QObject *parent)
    : QObject(parent)
{
    m_tick.setInterval(50);
    connect(&m_tick, &QTimer::timeout, this, &CaptureSession::onCaptureTick);
}

QString CaptureSession::toast() const { return m_toast; }
QString CaptureSession::state() const { return m_state; }
QString CaptureSession::mode() const { return m_mode; }
QString CaptureSession::quality() const { return m_quality; }
QString CaptureSession::facing() const { return m_facing; }
bool CaptureSession::voiceLocked() const { return m_voiceLocked; }
bool CaptureSession::cameraOpen() const { return m_cameraOpen; }
int CaptureSession::clipRemainS() const { return m_clipRemainS; }

double CaptureSession::level() const
{
    return m_media ? m_media->level() : 0;
}

CaptureIndex *CaptureSession::index() const { return m_index; }
FaceIndex *CaptureSession::faceIndex() const { return m_faceIndex; }
StorageSource *CaptureSession::storage() const { return m_storage; }
ClockSource *CaptureSession::clock() const { return m_clock; }
IPlatformServices *CaptureSession::platform() const { return m_platform; }
QString CaptureSession::mediaRoot() const { return m_mediaRoot; }
DayStamp CaptureSession::dayStamp() const { return m_stamp; }

void CaptureSession::setRecent(CaptureRecentModel *recent)
{
    m_recent = recent;
}

void CaptureSession::setMode(const QString &mode)
{
    if (mode != kPhoto && mode != kVideo)
        return;
    if (m_mode == mode)
        return;
    m_mode = mode;
    emit modeChanged();
}

void CaptureSession::setQuality(const QString &quality)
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

void CaptureSession::setFacing(const QString &facing)
{
    if (facing != QLatin1String("front") && facing != QLatin1String("rear"))
        return;
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (m_facing == facing)
        return;
    m_facing = facing;
    if (m_media)
        m_media->setFacing(m_facing);
    emit facingChanged();
}

void CaptureSession::setDayStamp(const DayStamp &stamp)
{
    m_stamp = stamp;
}

void CaptureSession::setSources(MediaSource *media, ClockSource *clock,
                                LocationSource *location, StorageSource *storage)
{
    m_media = media;
    m_clock = clock;
    m_location = location;
    m_storage = storage;
}

void CaptureSession::setMedia(MediaSource *media)
{
    if (media)
        m_media = media;
}

void CaptureSession::setLocation(LocationSource *location)
{
    m_location = location;
}

void CaptureSession::setIndex(CaptureIndex *index)
{
    m_index = index;
    refreshRecent();
}

void CaptureSession::setFaceIndex(FaceIndex *index)
{
    m_faceIndex = index;
}

void CaptureSession::setSpeech(ISpeechController *speech)
{
    if (m_speech)
        disconnect(m_speech, nullptr, this, nullptr);
    m_speech = speech;
    if (!m_speech)
        return;
    connect(m_speech, &ISpeechController::recognized,
            this, &CaptureSession::onSpeechRecognized);
    connect(m_speech, &ISpeechController::error,
            this, &CaptureSession::onSpeechError);
}

void CaptureSession::indexIdle()
{
    if (!m_faceIndex)
        return;
    m_faceIndex->indexVisible(m_index, m_mediaRoot);
}

void CaptureSession::setAppStatePath(const QString &path)
{
    m_appStatePath = path;
}

void CaptureSession::setMediaRoot(const QString &root)
{
    m_mediaRoot = root;
}

void CaptureSession::setPlatform(IPlatformServices *platform)
{
    m_platform = platform;
}

void CaptureSession::writeClockAnchor()
{
    if (!m_index)
        return;
    IPlatformServices *p = m_platform ? m_platform : stubPlatformServices();
    const QDateTime wall = m_clock ? m_clock->wallNow() : QDateTime::currentDateTime();
    const ClockAnchor a = sampleAnchor(*p, wall.toMSecsSinceEpoch(),
                                       wall.offsetFromUtc() / 60, m_stamp.shipOffsetMin);
    m_index->appendClock(clockFromAnchor(a));
}

void CaptureSession::notePositionFix()
{
    if (!m_location || !m_location->coords().has_value())
        return;
    // K39 wants an anchor on every fix, and this one still records boot_wall
    // and the zone. What it no longer records is a trusted instant: W5 struck
    // that, so a fix reaching here carries no clock the ledger may believe.
    writeClockAnchor();
}

void CaptureSession::setToast(const QString &text)
{
    m_toast = text;
    emit toastChanged();
}

void CaptureSession::setState(const QString &state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}

QString CaptureSession::deviceId() const
{
    if (m_platform)
        return m_platform->deviceId();
    return stubPlatformServices()->deviceId();
}

bool CaptureSession::firstUseDone() const
{
    if (m_appStatePath.isEmpty())
        return false;
    QJsonObject body;
    if (!JsonFileStore::read(m_appStatePath, &body))
        return false;
    return body.value(QStringLiteral("first_use_done")).toBool();
}

void CaptureSession::persistFirstUse()
{
    if (m_appStatePath.isEmpty())
        return;
    QJsonObject body;
    body.insert(QStringLiteral("first_use_done"), true);
    JsonFileStore::write(m_appStatePath, body);
}

bool CaptureSession::storageRefused(qint64 bytes)
{
    if (m_storage && !m_storage->canAccept(bytes)) {
        setState(kFull);
        setToast(QStringLiteral("Storage is low"));
        return true;
    }
    return false;
}

bool CaptureSession::storageRefusedVideo()
{
    if (m_storage && !m_storage->canAcceptVideo(m_quality)) {
        setState(kFull);
        setToast(QStringLiteral("Storage is low"));
        return true;
    }
    return false;
}

void CaptureSession::warnStorageIfNeeded()
{
    if (m_storage && m_storage->shouldWarn())
        setToast(QStringLiteral("Storage is low"));
}

void CaptureSession::refreshRecent()
{
    if (!m_recent)
        return;
    QVector<CaptureRecord> rows;
    if (m_index)
        rows = m_index->listVisible();
    std::reverse(rows.begin(), rows.end());
    m_recent->setRows(rows);
}

bool CaptureSession::commitTake(const QString &kind, const MediaTake &take)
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
    qWarning("capture committed kind=%s id=%s path=%s bytes=%lld",
             qPrintable(kind), qPrintable(row.id),
             qPrintable(QDir(m_mediaRoot).filePath(row.path)),
             static_cast<long long>(size));
    writeClockAnchor();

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

void CaptureSession::requestTranscript(const QString &id, const QString &path)
{
    if (!m_speech || !m_speech->available())
        return;
    if (m_speech->listening() || !m_pendingTranscriptId.isEmpty())
        return;
    if (!m_speech->tryAcquire(QStringLiteral("capture")))
        return;
    m_pendingTranscriptId = id;
    const QString abs = QFileInfo(path).isAbsolute()
        ? path
        : QDir(m_mediaRoot).absoluteFilePath(path);
    m_speech->startListeningFile(abs);
}

void CaptureSession::onSpeechRecognized(const QString &text)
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

void CaptureSession::onSpeechError(const QString &)
{
    m_pendingTranscriptId.clear();
    if (m_speech)
        m_speech->release(QStringLiteral("capture"));
}

void CaptureSession::startVoice()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (storageRefused(1))
        return;
    warnStorageIfNeeded();
    if (m_media && !m_media->permitted(MediaKind::Voice))
        m_media->requestPermission(MediaKind::Voice);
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

void CaptureSession::stopVoice()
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

void CaptureSession::onCaptureTick()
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
        // A real device can land the first still past 3 s (first still after
        // preview, thermal throttle); the backstop exists for the take that
        // never lands, so photo waits 150 ticks (7.5 s) and voice/video keep
        // the 15 s recorder-finalization window.
        const int limit = m_saveKind == kPhoto ? 150 : 300;
        if (m_saveTicks < limit)
            return;
        // The stall the binding repro lost photos to: the source parks the
        // take and no callback ever fires. Before the backstop discards the
        // take, re-request the still once on the camera that is still active.
        // One shot only - a second stall is the abort below.
        if (m_saveKind == kPhoto && !m_stillRetried && m_media
            && m_media->retryStill()) {
            m_stillRetried = true;
            m_saveTicks = 0;
            qWarning("photo harvest stalled; re-requested the still");
            return;
        }
        m_media->abort();
        finishHarvest({}, true);
        return;
    }
    MediaTake take;
    if (m_media)
        m_media->takePending(&take);
    finishHarvest(take);
}

void CaptureSession::finishHarvest(const MediaTake &take, bool timedOut)
{
    m_tick.stop();
    const QString kind = m_saveKind.isEmpty() ? kVoice : m_saveKind;
    const bool cameraKind = kind == kPhoto || kind == kVideo;
    const QString back = cameraKind ? m_afterSave : kIdle;
    const bool empty = take.bytes.isEmpty() && take.tempPath.isEmpty();
    if (empty) {
        qWarning("capture take lost kind=%s timedOut=%d", qPrintable(kind),
                 timedOut ? 1 : 0);
        if (cameraKind && m_cameraOpen)
            setState(kPreview);
        else
            setState(kDenied);
        // The backstop fires while the camera is open and working, so the
        // permission-refusal sentence would read as a broken camera. The
        // take was lost to the stall; the camera was not.
        if (timedOut && kind == kPhoto)
            setToast(QStringLiteral("Camera stalled"));
        else
            setToast(cameraKind ? QStringLiteral("Need the camera")
                                : QStringLiteral("Need the mic"));
        return;
    }
    if (!commitTake(kind, take)) {
        qWarning("capture commit failed kind=%s bytes=%lld", qPrintable(kind),
                 static_cast<long long>(take.bytes.size()));
        // A silent return to preview read as "Saving..." then nothing - the
        // empty-Memories repro with no sentence anywhere. Storage-full already
        // spoke (and set its own state); every other refusal is this one.
        if (m_state != kFull)
            setToast(QStringLiteral("Could not save"));
        if (m_state == kSaving)
            setState(back.isEmpty() ? kIdle : back);
        return;
    }
    setState(back.isEmpty() ? kIdle : back);
}

void CaptureSession::lockVoice()
{
    if (m_state != kRecording)
        return;
    if (m_voiceLocked)
        return;
    m_voiceLocked = true;
    emit stateChanged();
}

void CaptureSession::openCamera()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (m_media && !m_media->permitted(MediaKind::Photo)) {
        if (!m_media->requestPermission(MediaKind::Photo)
            || !m_media->permitted(MediaKind::Photo)) {
            setState(kDenied);
            setToast(QStringLiteral("Need the camera"));
            return;
        }
    }
    if (m_media) {
        m_media->setFacing(m_facing);
        m_media->start(MediaKind::Photo);
    }
    m_cameraOpen = true;
    setState(kPreview);
}

void CaptureSession::closeCamera()
{
    if (m_state == kSaving && m_saveKind == kPhoto) {
        m_tick.stop();
        m_saveTicks = 0;
        m_stillRetried = false;
        m_saveKind.clear();
        m_afterSave.clear();
        if (m_media) {
            m_media->abort();
            m_media->setVideoOutput(nullptr);
            m_media->stop(nullptr);
        }
        m_cameraOpen = false;
        setState(kIdle);
        setToast(QStringLiteral("Capture discarded"));
        return;
    }
    if (m_state == kSaving)
        return;
    // Viewfinder Close must dismiss even mid-clip. Voice (no camera) stays.
    if (m_state == kRecording) {
        if (!m_cameraOpen)
            return;
        if (m_media)
            m_media->abort();
        m_voiceLocked = false;
        m_clipRemainS = 0;
        emit clipRemainSChanged();
    }
    if (m_media) {
        m_media->setVideoOutput(nullptr);
        m_media->stop(nullptr);
    }
    m_cameraOpen = false;
    setState(kIdle);
}

void CaptureSession::setVideoOutput(QObject *output)
{
    if (m_media)
        m_media->setVideoOutput(output);
}

void CaptureSession::takePhoto()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (storageRefused(1))
        return;
    warnStorageIfNeeded();
    if (m_media && !m_media->permitted(MediaKind::Photo))
        m_media->requestPermission(MediaKind::Photo);
    if (!m_media || !m_media->permitted(MediaKind::Photo)) {
        setState(kDenied);
        setToast(QStringLiteral("Need the camera"));
        return;
    }
    m_saveKind = kPhoto;
    m_afterSave = m_state == kPreview ? kPreview : kIdle;
    m_stillRetried = false;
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
        qWarning("capture commit failed kind=%s bytes=%lld", qPrintable(kPhoto),
                 static_cast<long long>(take.bytes.size()));
        if (m_state != kFull)
            setToast(QStringLiteral("Could not save"));
        if (m_state == kSaving)
            setState(m_afterSave.isEmpty() ? kIdle : m_afterSave);
        return;
    }
    setState(m_afterSave.isEmpty() ? kIdle : m_afterSave);
}

void CaptureSession::startVideo()
{
    if (m_state == kRecording || m_state == kSaving)
        return;
    if (storageRefusedVideo())
        return;
    warnStorageIfNeeded();
    if (m_media)
        m_media->setQuality(m_quality);
    if (m_media && !m_media->permitted(MediaKind::Video))
        m_media->requestPermission(MediaKind::Video);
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

void CaptureSession::stopVideo()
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
