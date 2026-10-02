#include "capture/CaptureController.h"

#include "../../app/StartupClock.h"

#include "capture/CaptureStorage.h"
#include "capture/ScanState.h"
#include "capture/DayBinder.h"

#include <QDir>
#include <QQmlEngine>
#include <QStandardPaths>

#include <thread>

namespace {

QString g_productionRoot;
bool g_startupFrameShown = false;
bool g_deferStartupScan = false;
bool g_holdStartupScan = false;
bool g_scanWaiting = false;
bool g_wireWaiting = false;
bool g_indexLoading = false;

} // namespace

CaptureController::CaptureController(QObject *parent)
    : QObject(parent)
    , m_recent(this)
    , m_session(this)
    , m_scan(new ScanSession(this))
{
    m_session.setRecent(&m_recent);
    connect(&m_session, &CaptureSession::toastChanged, this, &CaptureController::toastChanged);
    connect(&m_session, &CaptureSession::stateChanged, this, &CaptureController::stateChanged);
    connect(&m_session, &CaptureSession::modeChanged, this, &CaptureController::modeChanged);
    connect(&m_session, &CaptureSession::qualityChanged, this, &CaptureController::qualityChanged);
    connect(&m_session, &CaptureSession::facingChanged, this, &CaptureController::facingChanged);
    connect(&m_session, &CaptureSession::stillSaved, this, [this](const QString &url) {
        m_lastStillUrl = url;
        emit lastStillUrlChanged();
        emit stillSaved();
    });
    connect(&m_session, &CaptureSession::clipRemainSChanged, this,
            &CaptureController::clipRemainSChanged);
    connect(&m_session, &CaptureSession::voiceElapsedSChanged, this,
            &CaptureController::voiceElapsedSChanged);
    connect(&m_session, &CaptureSession::levelChanged, this, &CaptureController::levelChanged);
    // The recent model is CONSTANT, so nothing downstream of it is
    // notified when its rows move. emptyLine is, through here.
    connect(&m_recent, &QAbstractItemModel::modelReset, this,
            &CaptureController::recentChanged);
    connect(&m_recent, &QAbstractItemModel::rowsInserted, this,
            &CaptureController::recentChanged);
    connect(&m_recent, &QAbstractItemModel::rowsRemoved, this,
            &CaptureController::recentChanged);
}

CaptureController *CaptureController::instance()
{
    static CaptureController *const cap = [] {
        CaptureController *c = new CaptureController(nullptr);
        if (c->m_scan != ScanSession::instance()) {
            delete c->m_scan;
            c->m_scan = ScanSession::instance();
        }
        return c;
    }();
    return cap;
}

CaptureController *CaptureController::create(QQmlEngine *, QJSEngine *)
{
    StartupClock::instance().mark(QStringLiteral("capture_create"));
    CaptureController *cap = instance();
    // The ledger walk (index.json plus every file under captures/) is seconds
    // on a phone that already has photos. Today does not read it. Hold the
    // wire until the first frame has been marked.
    if (g_deferStartupScan && !g_startupFrameShown) {
        g_wireWaiting = true;
        g_scanWaiting = true;
    } else {
        cap->wireProduction();
        cap->notePositionFix();
        cap->scanOnOpen();
    }
    StartupClock::instance().mark(QStringLiteral("capture_ready"));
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

QString CaptureController::emptyLine() const
{
    if (m_recent.rowCount() > 0)
        return {};
    // Deliberately Memories' sentence with `yet` on it, not a second wording
    // for the same fact: the two screens list different sets of the same
    // thing, and a traveler who reads both should not have to work out
    // whether they mean different things. It names the capture, not the
    // camera - this overlay is reached on a desktop build with no camera at
    // all, where "no camera" would be the wrong sentence.
    return QStringLiteral("Nothing captured yet.");
}

bool CaptureController::importOpen() const
{
    return m_importOpen;
}

QVector<ScanOffer> CaptureController::rankedOffers() const
{
    return m_scan->offers();
}

QString CaptureController::toast() const { return m_session.toast(); }
QString CaptureController::state() const { return m_session.state(); }
QString CaptureController::mode() const { return m_session.mode(); }
QString CaptureController::quality() const { return m_session.quality(); }
bool CaptureController::voiceLocked() const { return m_session.voiceLocked(); }
bool CaptureController::cameraOpen() const { return m_session.cameraOpen(); }
int CaptureController::clipRemainS() const { return m_session.clipRemainS(); }
int CaptureController::voiceElapsedS() const { return m_session.voiceElapsedS(); }
double CaptureController::level() const { return m_session.level(); }

QAbstractItemModel *CaptureController::recentModel() const
{
    return const_cast<CaptureRecentModel *>(&m_recent);
}

void CaptureController::setMode(const QString &mode)
{
    m_session.setMode(mode);
}

void CaptureController::setQuality(const QString &quality)
{
    m_session.setQuality(quality);
}

QString CaptureController::facing() const
{
    return m_session.facing();
}

void CaptureController::setFacing(const QString &facing)
{
    m_session.setFacing(facing);
}

QString CaptureController::lastStillUrl() const
{
    return m_lastStillUrl;
}

void CaptureController::setDayStamp(const DayStamp &stamp)
{
    m_session.setDayStamp(stamp);
    m_scan->setDayStamp(stamp);
}

void CaptureController::setSources(MediaSource *media, ClockSource *clock,
                                   LocationSource *location, StorageSource *storage)
{
    m_session.setSources(media, clock, location, storage);
    m_scan->setClock(clock);
    m_scan->setStorage(storage);
}

void CaptureController::setProductionMedia(MediaSource *media)
{
    m_productionMedia = media;
    if (m_wired && media)
        m_session.setMedia(media);
}

void CaptureController::setLocationSource(LocationSource *location)
{
    m_productionLocation = location;
    if (m_wired)
        m_session.setLocation(location);
}

void CaptureController::setIndex(CaptureIndex *index)
{
    m_session.setIndex(index);
    m_scan->setIndex(index);
}

CaptureIndex *CaptureController::index() const
{
    return m_session.index();
}

FaceIndex *CaptureController::faceIndex() const
{
    return m_session.faceIndex();
}

ImportResult CaptureController::approve(const QString &key)
{
    return m_scan->approve(key);
}

void CaptureController::ensureProduction()
{
    wireProduction();
}

void CaptureController::setFaceIndex(FaceIndex *index)
{
    m_session.setFaceIndex(index);
}

void CaptureController::setSpeech(ISpeechController *speech)
{
    m_session.setSpeech(speech);
}

void CaptureController::indexIdle()
{
    m_session.indexIdle();
}

void CaptureController::setAppStatePath(const QString &path)
{
    m_session.setAppStatePath(path);
}

void CaptureController::setMediaRoot(const QString &root)
{
    m_session.setMediaRoot(root);
    m_scan->setMediaRoot(root);
}

void CaptureController::setPlatform(IPlatformServices *platform)
{
    m_session.setPlatform(platform);
    m_scan->setPlatform(platform);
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
    m_scan->setScanner(scanner);
}

void CaptureController::setScanState(ScanState *state)
{
    m_scan->setScanState(state);
}

void CaptureController::setTripWindow(const TripWindow &trip)
{
    const bool becameReady = m_scan->tripWindow().days.isEmpty() && !trip.days.isEmpty();
    m_scan->setTripWindow(trip);
    if (becameReady)
        scanOnOpen();
}

void CaptureController::setEye(EyeState *eye)
{
    m_scan->setEye(eye);
}

void CaptureController::deferStartupScan()
{
    g_startupFrameShown = false;
    g_deferStartupScan = true;
}

void CaptureController::holdStartupScanForTest(bool hold)
{
    g_holdStartupScan = hold;
}

void CaptureController::cancelStartupHoldForTest()
{
    g_deferStartupScan = false;
    g_startupFrameShown = false;
    g_holdStartupScan = false;
    g_wireWaiting = false;
    g_scanWaiting = false;
}

bool CaptureController::productionIndexLoading()
{
    return g_indexLoading;
}

void CaptureController::releaseStartupScan()
{
    const bool wire = g_wireWaiting;
    g_startupFrameShown = true;
    g_holdStartupScan = false;
    g_wireWaiting = false;
    if (wire) {
        instance()->wireProduction();
        return;
    }
    if (!g_scanWaiting)
        return;
    g_scanWaiting = false;
    instance()->scanOnOpen();
}

void CaptureController::scanOnOpen()
{
    if (g_holdStartupScan || (g_deferStartupScan && !g_startupFrameShown)) {
        g_scanWaiting = true;
        return;
    }
    g_scanWaiting = false;
    m_scan->open();
    if (!m_scan->toast().isEmpty())
        m_session.setToast(m_scan->toast());
}

void CaptureController::notePositionFix()
{
    m_session.notePositionFix();
}

void CaptureController::startVoice() { m_session.startVoice(); }
void CaptureController::stopVoice() { m_session.stopVoice(); }
void CaptureController::lockVoice() { m_session.lockVoice(); }
void CaptureController::openCamera() { m_session.openCamera(); }
void CaptureController::closeCamera() { m_session.closeCamera(); }
void CaptureController::takePhoto() { m_session.takePhoto(); }
void CaptureController::startVideo() { m_session.startVideo(); }
void CaptureController::stopVideo() { m_session.stopVideo(); }
void CaptureController::setVideoOutput(QObject *output)
{
    m_session.setVideoOutput(output);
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
    setPlatform(platformServices());
    static FileCaptureIndex idx(captures, *platformServices());
    static SystemClockSource clock;
    static CaptureStorage storage;
    storage.setRoot(captures);
    setSources(m_productionMedia, &clock, m_productionLocation, &storage);
    static ScanState scanState(captures);
    setScanState(&scanState);
    m_faceIdle.setInterval(15000);
    connect(&m_faceIdle, &QTimer::timeout, this, &CaptureController::indexIdle);
    m_faceIdle.start();
    // After the first frame, read the ledger off the UI thread. setIndex
    // lists it again, and the second read is then a no-op.
    if (g_deferStartupScan && g_startupFrameShown) {
        // The object exists. Its directory is known. The file walk is the
        // slow part, and Drive only needs the directory to start a sign-in.
        m_session.adoptIndex(&idx);
        m_scan->setIndex(&idx);
        g_indexLoading = true;
        std::thread([this, index = &idx] {
            index->listVisible();
            QMetaObject::invokeMethod(
                this, [this, index] {
                    g_indexLoading = false;
                    StartupClock::instance().mark(QStringLiteral("capture_index"));
                    setIndex(index);
                    notePositionFix();
                    emit productionIndexReady();
                    if (!g_scanWaiting)
                        return;
                    g_scanWaiting = false;
                    scanOnOpen();
                },
                Qt::QueuedConnection);
        }).detach();
        return;
    }
    setIndex(&idx);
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
    if (m_session.state() == QLatin1String("recording")
        || m_session.state() == QLatin1String("saving"))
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
    if (m_session.state() == QLatin1String("recording")
        || m_session.state() == QLatin1String("saving"))
        return;
    if (!m_picker)
        return;
    m_importStampOverride.reset();
    applyImport(m_picker->pick());
}

void CaptureController::importPhotosToDay(const QString &dayDate)
{
    if (m_session.state() == QLatin1String("recording")
        || m_session.state() == QLatin1String("saving"))
        return;
    if (!m_picker)
        return;
    const QString day = dayDate.trimmed();
    if (day.isEmpty())
        return;
    DayStamp stamp;
    stamp.date = day;
    for (const BinderDay &bd : m_scan->tripWindow().days) {
        if (bd.date.toString(Qt::ISODate) == day) {
            stamp.dayId = bd.id;
            stamp.shipOffsetMin = bd.shipOffsetMin;
            stamp.offsetSource = QStringLiteral("day_field");
            break;
        }
    }
    m_importStampOverride = stamp;
    applyImport(m_picker->pick());
}

void CaptureController::applyImport(const QVector<PickedPhoto> &photos)
{
    // Gallery cancel / empty selection - dismiss ImportSheet if it was open.
    if (photos.isEmpty()) {
        m_importStampOverride.reset();
        closeImport();
        return;
    }
    MediaImport importer;
    importer.setIndex(m_session.index());
    importer.setStorage(m_session.storage());
    importer.setClock(m_session.clock());
    importer.setPlatform(m_session.platform());
    importer.setMediaRoot(m_session.mediaRoot());
    const bool fileByPhotoDate = !m_importStampOverride.has_value();
    const DayStamp stamp = m_importStampOverride.value_or(m_session.dayStamp());
    m_importStampOverride.reset();
    importer.setDayStamp(stamp);
    importer.setFileByPhotoDate(fileByPhotoDate);
    const ImportResult result = importer.ingest(photos);
    if (result.added > 0 || result.duplicates > 0)
        m_session.refreshRecent();
    if (result.storageFull) {
        m_session.setState(QStringLiteral("full"));
        m_session.setToast(QStringLiteral("Storage is low"));
        closeImport();
        return;
    }
    if (result.added == 0) {
        if (result.duplicates > 0)
            m_session.setToast(QStringLiteral("Already imported"));
        else if (result.trashDuplicates > 0)
            m_session.setToast(QString());
        closeImport();
        return;
    }
    const bool first = !m_session.firstUseDone();
    m_session.persistFirstUse();
    if (first)
        m_session.setToast(QStringLiteral("Saved to you only."));
    else
        m_session.setToast(QStringLiteral("Photo saved"));
    closeImport();
}
