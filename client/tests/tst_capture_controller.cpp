// Brief 15 PR 2. CaptureController fakes, locked toasts, first-use, drain,
// K9 stamp, K21 no device_local.json, K29 no transport.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QAbstractItemModel>
#include <QDir>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QUuid>

#include "JsonFileStore.h"
#include "capture/CaptureController.h"
#include "capture/CaptureClock.h"
#include "capture/QtLocationSource.h"
#include "capture/ScanSession.h"
#include "support/FakeCaptureSources.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeLibraryScanner.h"
#include "fake/FakePhotoPicker.h"
#include "fake/FakePlatformServices.h"

namespace {

const QByteArray kVoice = QByteArrayLiteral("VOICE");
const QByteArray kPhoto = QByteArrayLiteral("PHOTO");
const QByteArray kVideo = QByteArrayLiteral("VIDEO");

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QJsonObject readJson(const QString &path)
{
    return QJsonDocument::fromJson(readRaw(path)).object();
}

bool treeNamesDeviceLocal(const QString &root)
{
    QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        if (QFileInfo(it.next()).fileName() == QLatin1String("device_local.json"))
            return true;
    }
    return false;
}

QString sourceBlob(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_CLIENT_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll());
}

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    CaptureController cap{nullptr};

    Harness()
    {
        cap.setIndex(&index);
        cap.setPlatform(&platform);
        cap.setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        cap.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        cap.setSources(&media, &clock, &location, &storage);
        DayIdentityRow day;
        day.date = QDate(2026, 9, 28);
        day.id = QStringLiteral("day_02");
        day.portName = QStringLiteral("Halifax");
        day.segmentTimeOffsetMin = 0;
        cap.setDayStamp(dayStampFrom(&day));
    }

    QString mediaFileFor(const CaptureRecord &row) const
    {
        return QDir(QDir(tmp.path()).filePath(QStringLiteral("captures")))
            .filePath(row.path);
    }
};

} // namespace

class TstCaptureController : public QObject
{
    Q_OBJECT

private slots:
    void firstVoiceTakeToastsFirstUseAndWritesBytes();
    void secondVoiceTakeToastsRecordingAndVoiceSaved();
    void photoTakeToastsPhotoSavedAfterFirstUse();
    void levelIsZeroOnFakeWhileRecording();
    void setDayStampZeroIsDayFieldAbsentUnknownNullEmptyDate();
    void drainIsNoOp();
    void takeDoesNotInvokeTransportAndSourcesOmitArtworkSession();
    void openCameraMovesToPreview();
    void deniedFakeSetsDeniedAndNeedToasts();
    void storageFullSetsFullAndStorageIsLow();
    void videoTakeToastsVideoSaved();
    void lockVoiceKeepsRecording();
    void recentModelIsReverseChronological();
    void anEmptyTakeListSaysSoAndAFullOneDoesNot();
    void theEmptyLineIsTheOneTheScreenPaints();
    void clipCapToastsLimit();
    void productionIndexWaitsForTheFirstFrame();
    void aShownFrameLoadsTheIndexOffTheUiThread();
    void importPhotosToDayCopiesTheMatchingBinderDay();
    void createReturnsIdleSingleton();
    void createWithoutProductionMediaDoesNotSaveFixtureBytes();
    void wireProductionPlantsNoFakeAndMainConstructsGraph();
    void createOpensScanAfterTripWindow();
    void startupScanWaitsUntilReleased();
    void modeAndQualityRejectUnknown();
    void emptyBytesAndEmptyRootDoNotToastSaved();
    void idleNoOpsAndNullSources();
    void locationCopiedOntoRow();
    void recentModelGuardsAndRoles();
    void emptyAppStateKeepsFirstUseToast();
    void noPlatformUsesStubDeviceId();
    void fakeSourceEdgesAndWriteFailures();
    void consecutiveSameToastsStillNotify();
    void openCameraDoesNotAbandonLockedVoice();
    void firstUseCappedVideoKeepsPrivacyToast();
    void importPhotosToastsFirstUseAndPhotoSaved();
    void importPhotosToDayStampsThatDay();
    void importPhotosToDayGuardsEmptyAndBusy();
    void importStorageFullAfterHitsStillRefreshes();
    void toastSentencesWalkTheOutcomeTable();
    void recordingCloseLegsStaySilent();
    void qmlCarriesNoToastLiterals();
};

void TstCaptureController::firstVoiceTakeToastsFirstUseAndWritesBytes()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();

    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("voice"));
    QCOMPARE(row.source, QStringLiteral("app_capture"));
    QCOMPARE(row.backup, QStringLiteral("local_only"));
    QCOMPARE(row.screened, false);
    QCOMPARE(row.deviceLocalId, h.platform.deviceId());
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(row.shipOffsetMin, std::optional<int>{0});
    QCOMPARE(row.dayDate, QStringLiteral("2026-09-28"));
    QVERIFY(QFileInfo::exists(h.mediaFileFor(row)));
    QCOMPARE(readRaw(h.mediaFileFor(row)), kVoice);

    const QJsonObject app = readJson(
        QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json")));
    QCOMPARE(app.value(QStringLiteral("first_use_done")).toBool(), true);
    QVERIFY(!app.contains(QStringLiteral("device_id")));
    QVERIFY(!app.contains(QStringLiteral("device_local_id")));
    QCOMPARE(app.keys().size(), 1);
    QVERIFY(!treeNamesDeviceLocal(h.tmp.path()));
}

void TstCaptureController::secondVoiceTakeToastsRecordingAndVoiceSaved()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));

    h.cap.startVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Recording"));
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    QCOMPARE(h.index.listVisible().size(), 2);
}

void TstCaptureController::photoTakeToastsPhotoSavedAfterFirstUse()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    h.cap.openCamera();
    h.cap.takePhoto();
    QCOMPARE(h.cap.toast(), QStringLiteral("Photo saved"));
    QCOMPARE(h.index.listVisible().last().kind, QStringLiteral("photo"));
    QCOMPARE(readRaw(h.mediaFileFor(h.index.listVisible().last())), kPhoto);
}

void TstCaptureController::levelIsZeroOnFakeWhileRecording()
{
    Harness h;
    h.cap.startVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QCOMPARE(h.cap.level(), 0.0);
    h.cap.stopVoice();
}

void TstCaptureController::setDayStampZeroIsDayFieldAbsentUnknownNullEmptyDate()
{
    Harness h;
    DayIdentityRow zero;
    zero.date = QDate(2026, 9, 28);
    zero.segmentTimeOffsetMin = 0;
    h.cap.setDayStamp(dayStampFrom(&zero));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().last().offsetSource, QStringLiteral("day_field"));
    QCOMPARE(h.index.listVisible().last().shipOffsetMin, std::optional<int>{0});

    DayIdentityRow absent;
    absent.date = QDate(2026, 9, 30);
    absent.segmentTimeOffsetMin = std::nullopt;
    h.cap.setDayStamp(dayStampFrom(&absent));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().last().offsetSource, QStringLiteral("unknown"));
    QCOMPARE(h.index.listVisible().last().dayDate, QStringLiteral("2026-09-30"));

    h.cap.setDayStamp(dayStampFrom(nullptr));
    h.cap.startVoice();
    h.cap.stopVoice();
    QVERIFY(h.index.listVisible().last().dayDate.isEmpty());
}

void TstCaptureController::drainIsNoOp()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    const int starts = h.media.startCount();
    const int rows = h.index.listVisible().size();

    qunsetenv("TP_MEMORIES_EMAIL");
    h.cap.drain();
    qputenv("TP_MEMORIES_EMAIL", "artwork-client@tripplanner.local");
    h.cap.drain();
    qputenv("TP_MEMORIES_EMAIL", "traveler@example.com");
    qputenv("TP_ARTWORK_EMAIL", "artwork-client@tripplanner.local");
    h.cap.drain();
    qunsetenv("TP_ARTWORK_EMAIL");
    qputenv("TP_MEMORIES_EMAIL", "traveler@example.com");
    h.cap.drain();
    qunsetenv("TP_MEMORIES_EMAIL");

    QCOMPARE(h.cap.approve(QStringLiteral("missing")).added, 0);
    (void)h.cap.faceIndex();

    QCOMPARE(h.media.startCount(), starts);
    QCOMPARE(h.index.listVisible().size(), rows);
}

void TstCaptureController::takeDoesNotInvokeTransportAndSourcesOmitArtworkSession()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 1);

    const QString controller = sourceBlob(QStringLiteral("capture/CaptureController.cpp"))
        + sourceBlob(QStringLiteral("capture/CaptureController.h"))
        + sourceBlob(QStringLiteral("capture/CaptureSession.cpp"))
        + sourceBlob(QStringLiteral("capture/CaptureSession.h"))
        + sourceBlob(QStringLiteral("capture/ScanSession.cpp"))
        + sourceBlob(QStringLiteral("capture/ScanSession.h"))
        + sourceBlob(QStringLiteral("capture/CaptureSources.h"));
    QVERIFY(!controller.contains(QLatin1String("ArtworkSession")));
    QVERIFY(!controller.contains(QLatin1String("QNetwork")));
    QVERIFY(!controller.contains(QLatin1String("TP_URL")));
    QVERIFY(!controller.contains(QLatin1String(":8091")));

    const QString cpp = sourceBlob(QStringLiteral("capture/CaptureController.cpp"));
    QRegularExpression drainRe(QStringLiteral("\\bdrain\\s*\\("));
    int drainHits = 0;
    auto it = drainRe.globalMatch(cpp);
    while (it.hasNext()) {
        it.next();
        ++drainHits;
    }
    QCOMPARE(drainHits, 1);
}

void TstCaptureController::openCameraMovesToPreview()
{
    Harness h;
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
}

void TstCaptureController::deniedFakeSetsDeniedAndNeedToasts()
{
    Harness h;
    h.media.setMicDenied(true);
    h.cap.startVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("denied"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the mic"));
    QVERIFY(h.index.listVisible().isEmpty());

    h.media.setMicDenied(false);
    h.media.setCameraDenied(true);
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("denied"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    h.cap.takePhoto();
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    h.cap.startVideo();
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(h.index.listVisible().isEmpty());

    Harness still;
    still.media.setCaptureStillFails(true);
    still.cap.takePhoto();
    QCOMPARE(still.cap.state(), QStringLiteral("denied"));
    QCOMPARE(still.cap.toast(), QStringLiteral("Need the camera"));
}

void TstCaptureController::storageFullSetsFullAndStorageIsLow()
{
    Harness h;
    h.storage.setFull(true);
    h.cap.startVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("full"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Storage is low"));
    QVERIFY(h.index.listVisible().isEmpty());
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("full"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Storage is low"));
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("full"));
}

void TstCaptureController::videoTakeToastsVideoSaved()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QCOMPARE(h.cap.clipRemainS(), 180);
    h.cap.stopVideo();
    QCOMPARE(h.cap.toast(), QStringLiteral("Video saved"));
    QCOMPARE(h.index.listVisible().last().kind, QStringLiteral("video"));
    QCOMPARE(readRaw(h.mediaFileFor(h.index.listVisible().last())), kVideo);
}

void TstCaptureController::lockVoiceKeepsRecording()
{
    Harness h;
    h.cap.startVoice();
    h.cap.lockVoice();
    QVERIFY(h.cap.voiceLocked());
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    h.cap.stopVoice();
    QVERIFY(!h.cap.voiceLocked());
}

void TstCaptureController::recentModelIsReverseChronological()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    h.cap.takePhoto();
    QAbstractItemModel *model = h.cap.recentModel();
    QVERIFY(model);
    QCOMPARE(model->rowCount(), 2);
    QCOMPARE(model->index(0, 0).data(CaptureRecentModel::KindRole).toString(),
             QStringLiteral("photo"));
    QCOMPARE(model->index(1, 0).data(CaptureRecentModel::KindRole).toString(),
             QStringLiteral("voice"));
}

void TstCaptureController::anEmptyTakeListSaysSoAndAFullOneDoesNot()
{
    // The capture overlay painted a blank kraft field before the first take:
    // a back word, an import word, and nothing between them. Every other
    // screen in the app answers an empty list with a sentence - Ports, Pack,
    // Memories, both halves of the screening gallery - and this one answered
    // with silence, which reads as a screen that failed to load.
    Harness h;
    QCOMPARE(h.cap.recentModel()->rowCount(), 0);
    QVERIFY(!h.cap.emptyLine().isEmpty());

    // And it goes quiet once there is something to show, so the line never
    // sits above a list that contradicts it.
    QSignalSpy empty(&h.cap, &CaptureController::recentChanged);
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.recentModel()->rowCount(), 1);
    QVERIFY(h.cap.emptyLine().isEmpty());
    QVERIFY(empty.count() > 0);
}

void TstCaptureController::theEmptyLineIsTheOneTheScreenPaints()
{
    // ViewModel → QML. Ports, Pack and Memories each have a QML case that
    // the empty Text's `text` is the ViewModel line. Capture had only the
    // C++ property: deleting `text: Capture.emptyLine` from CaptureScreen.qml
    // left every C++ test green and shipped the blank overlay again. Word
    // budget lists the bind in CHROME so a rename of an existing bind fails,
    // and does not fail a bind that is simply gone.
    const QByteArray screen =
        readRepo(QStringLiteral("client/qml/CaptureScreen.qml"));
    QVERIFY2(!screen.isEmpty(), "CaptureScreen.qml is missing");
    QString body;
    const QStringList lines = QString::fromUtf8(screen).split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const int slashes = line.indexOf(QStringLiteral("//"));
        body += (slashes < 0 ? line : line.left(slashes));
        body += QLatin1Char('\n');
    }
    QVERIFY2(body.contains(QStringLiteral("objectName: \"captureEmpty\"")),
             "the empty plate has no objectName to bind a test to");
    QVERIFY2(body.contains(QStringLiteral("text: Capture.emptyLine")),
             "CaptureScreen must paint Capture.emptyLine, not a literal");
    QVERIFY2(body.contains(QStringLiteral("visible: Capture.emptyLine.length > 0")),
             "the empty plate must hide once a take exists");
}

void TstCaptureController::clipCapToastsLimit()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    h.media.setClipCapped(true);
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.cap.toast(), QStringLiteral("Clip limit 3 min"));
    QCOMPARE(h.index.listVisible().last().kind, QStringLiteral("video"));
}

void TstCaptureController::productionIndexWaitsForTheFirstFrame()
{
    CaptureController::deferStartupScan();
    QQmlEngine engine;
    CaptureController *cap = CaptureController::create(&engine, nullptr);
    QVERIFY(cap->index() == nullptr);
    CaptureController::cancelStartupHoldForTest();
}

void TstCaptureController::aShownFrameLoadsTheIndexOffTheUiThread()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::cancelStartupHoldForTest();
    CaptureController::setProductionRootForTest(tmp.path());
    CaptureController::deferStartupScan();
    CaptureController::releaseStartupScan();
    QVERIFY(!CaptureController::productionIndexLoading());

    QSignalSpy ready(CaptureController::instance(), &CaptureController::productionIndexReady);
    QQmlEngine engine;
    CaptureController *cap = CaptureController::create(&engine, nullptr);
    QVERIFY(ready.wait(5000));
    QVERIFY(cap->index() != nullptr);
    QVERIFY(!CaptureController::productionIndexLoading());
    CaptureController::cancelStartupHoldForTest();
    CaptureController::setProductionRootForTest(QString());
}

void TstCaptureController::createReturnsIdleSingleton()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    QQmlEngine engine;
    CaptureController *created = CaptureController::create(&engine, nullptr);
    QVERIFY(created);
    QCOMPARE(created, CaptureController::instance());
    QCOMPARE(created->state(), QStringLiteral("idle"));
    CaptureController *again = CaptureController::create(&engine, nullptr);
    QCOMPARE(again, created);
    created->ensureProduction();
    QVERIFY(!treeNamesDeviceLocal(tmp.path()));
    created->setIndex(nullptr);
    created->setSources(nullptr, nullptr, nullptr, nullptr);
    CaptureController::setProductionRootForTest(QString());
}

void TstCaptureController::createWithoutProductionMediaDoesNotSaveFixtureBytes()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    CaptureController::instance()->setProductionMedia(nullptr);
    QQmlEngine engine;
    CaptureController *cap = CaptureController::create(&engine, nullptr);
    QVERIFY(cap);
    cap->startVoice();
    cap->stopVoice();
    QCOMPARE(cap->toast(), QStringLiteral("Need the mic"));
    QCOMPARE(cap->state(), QStringLiteral("denied"));
    cap->takePhoto();
    QCOMPARE(cap->toast(), QStringLiteral("Need the camera"));
    cap->startVideo();
    QCOMPARE(cap->toast(), QStringLiteral("Need the camera"));
    FakeLocationSource loc;
    cap->setLocationSource(&loc);
    cap->setLocationSource(nullptr);
    QDirIterator it(tmp.path(), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QByteArray bytes = readRaw(it.next());
        QVERIFY(bytes != kPhoto);
        QVERIFY(bytes != kVoice);
        QVERIFY(bytes != kVideo);
    }
    cap->setIndex(nullptr);
    cap->setSources(nullptr, nullptr, nullptr, nullptr);
    CaptureController::setProductionRootForTest(QString());
}

void TstCaptureController::wireProductionPlantsNoFakeAndMainConstructsGraph()
{
    const QByteArray ctrl = readRepo(QStringLiteral("client/capture/CaptureController.cpp"));
    QVERIFY2(!ctrl.contains("FakeMediaSource"), "wireProduction plants no FakeMediaSource");
    QVERIFY2(!ctrl.contains("FakeLocationSource"), "wireProduction plants no FakeLocationSource");
    const QByteArray seam = readRepo(QStringLiteral("client/capture/CaptureSources.h"));
    QVERIFY2(!seam.isEmpty(), "client/capture/CaptureSources.h is missing");
    QVERIFY2(!seam.contains("class FakeMediaSource"),
             "FakeMediaSource still lives in the production capture header");
    QVERIFY2(!seam.contains("class FakeClockSource"),
             "FakeClockSource still lives in the production capture header");
    QVERIFY2(!seam.contains("class FakeLocationSource"),
             "FakeLocationSource still lives in the production capture header");
    QVERIFY2(!seam.contains("class FakeStorageSource"),
             "FakeStorageSource still lives in the production capture header");
    QVERIFY2(!seam.contains("FakeCaptureSources.h"),
             "the production capture header includes the test doubles");
    const QByteArray doubles =
        readRepo(QStringLiteral("client/tests/support/FakeCaptureSources.h"));
    QVERIFY2(doubles.contains("class FakeMediaSource"),
             "the capture doubles did not move to the test header");
    const int wireAt = ctrl.indexOf("CaptureController::wireProduction");
    QVERIFY(wireAt >= 0);
    const QByteArray wireBody = ctrl.mid(wireAt);
    QVERIFY2(wireBody.contains("QTimer::timeout"), "face idle timer armed");
    QVERIFY2(wireBody.contains("&CaptureController::indexIdle"),
             "face idle timer calls indexIdle");
    QVERIFY2(wireBody.contains("m_faceIdle.start()"), "face idle timer started");

    const QByteArray main = readRepo(QStringLiteral("app/main.cpp"));
    QVERIFY2(main.contains("setScanner"), "main.cpp constructs the scanner");
    QVERIFY2(main.contains("setFaceIndex"), "main.cpp constructs FaceIndex");
    QVERIFY2(main.contains("QtLocationSource"), "main.cpp constructs QtLocationSource");
    QVERIFY2(main.contains("OnnxFaceBackend"), "main.cpp constructs OnnxFaceBackend");
    QVERIFY2(main.contains("OcecEyeBackend"), "main.cpp constructs OcecEyeBackend");
    QVERIFY2(main.contains("setLocationSource"), "main.cpp binds last-known GNSS");

    const QByteArray loc = readRepo(QStringLiteral("client/capture/QtLocationSource.cpp"));
    QVERIFY2(loc.contains("getLastKnownLocation") || loc.contains("lastKnown"),
             "QtLocationSource is last-known only");
    QVERIFY2(!loc.contains("requestLocationUpdates"), "no live GNSS updates");
    QVERIFY2(!loc.contains("startUpdates"), "no live GNSS updates");

    // GpsFix.current used to wait four seconds on the UI thread for a callback
    // that only the UI thread could deliver. Cold open froze for that wait.
    const QByteArray gps = readRepo(QStringLiteral(
        "app/android/src/com/kelbyvp/tripplanner/GpsFix.java"));
    QVERIFY2(!gps.isEmpty(), "GpsFix.java is cited and must exist");
    QVERIFY2(gps.contains("getLastKnownLocation"), "a fix is the last known one");
    QVERIFY2(!gps.contains("CountDownLatch"), "a fix must not wait on the UI thread");
    QVERIFY2(!gps.contains("requestLocationUpdates"),
             "a fix must not request a live update");

    const QByteArray today = readRepo(QStringLiteral("features/today/TodayViewModel.cpp"));
    QVERIFY2(today.contains("tripWindowFrom(m_repo->days())"),
             "notifyAll calls tripWindowFrom(m_repo->days())");
    QVERIFY2(today.contains("CaptureController::instance()->setTripWindow"),
             "notifyAll calls CaptureController::setTripWindow");

    QtLocationSource gnss;
    QVERIFY(!gnss.coords().has_value());
    QVERIFY(!gnss.coords().has_value());
    QCOMPARE(gnss.accuracyM(), 0.0);
    QVERIFY(gnss.placeName().isEmpty());
    // The source reports a place, not an instant. W5 struck the timestamp seam
    // on 2026-09-06; tst_clock_anchor::noCapturePathCanSetGnssTrust guards it.

    CaptureController bare(nullptr);
    FakeLocationSource stored;
    bare.setLocationSource(&stored);
}

void TstCaptureController::createOpensScanAfterTripWindow()
{
    struct RecordingLibraryScanner : FakeLibraryScanner {
        mutable int enumerateCalls{0};
        mutable int daysAtEnumerate{-1};
        QVector<LibraryItem> enumerate() const override
        {
            ++enumerateCalls;
            daysAtEnumerate = ScanSession::instance()->tripWindow().days.size();
            return FakeLibraryScanner::enumerate();
        }
    };

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());

    RecordingLibraryScanner rec;
    rec.live = LibraryAccess::Full;
    ScanSession::instance()->setTripWindow(TripWindow{});
    CaptureController::instance()->setScanner(&rec);

    QQmlEngine engine;
    CaptureController *cap = CaptureController::create(&engine, nullptr);
    QVERIFY(cap);
    QCOMPARE(rec.enumerateCalls, 0);
    QCOMPARE(ScanSession::instance()->tripWindow().days.size(), 0);

    TripWindow window;
    window.start = QDate(2026, 9, 26);
    window.end = QDate(2026, 10, 12);
    BinderDay day;
    day.date = QDate(2026, 9, 28);
    day.id = QStringLiteral("day_02");
    window.days.append(day);
    cap->setTripWindow(window);

    QCOMPARE(rec.enumerateCalls, 1);
    QCOMPARE(rec.daysAtEnumerate, window.days.size());
    QCOMPARE(ScanSession::instance()->tripWindow().days.size(), window.days.size());
    QCOMPARE(ScanSession::instance()->tripWindow().days.at(0).date, day.date);
    QVERIFY(rec.daysAtEnumerate > 0);

    CaptureController::setProductionRootForTest(QString());
}

void TstCaptureController::startupScanWaitsUntilReleased()
{
    struct RecordingLibraryScanner : FakeLibraryScanner {
        mutable int enumerateCalls{0};
        QVector<LibraryItem> enumerate() const override
        {
            ++enumerateCalls;
            return FakeLibraryScanner::enumerate();
        }
    };

    RecordingLibraryScanner rec;
    rec.live = LibraryAccess::Full;
    ScanSession::instance()->setTripWindow(TripWindow{});
    CaptureController::instance()->setScanner(&rec);
    CaptureController::holdStartupScanForTest(true);

    TripWindow window;
    window.start = QDate(2026, 9, 26);
    window.end = QDate(2026, 10, 12);
    BinderDay day;
    day.date = QDate(2026, 9, 28);
    day.id = QStringLiteral("day_02");
    window.days.append(day);
    CaptureController::instance()->setTripWindow(window);
    QCOMPARE(rec.enumerateCalls, 0);

    CaptureController::releaseStartupScan();
    QCOMPARE(rec.enumerateCalls, 1);
    CaptureController::holdStartupScanForTest(false);
}

void TstCaptureController::modeAndQualityRejectUnknown()
{
    Harness h;
    h.cap.setMode(QStringLiteral("photo"));
    h.cap.setMode(QStringLiteral("video"));
    QCOMPARE(h.cap.mode(), QStringLiteral("video"));
    h.cap.setMode(QStringLiteral("video"));
    h.cap.setMode(QStringLiteral("nope"));
    QCOMPARE(h.cap.mode(), QStringLiteral("video"));
    h.cap.setQuality(QStringLiteral("smooth"));
    h.cap.setQuality(QStringLiteral("standard"));
    QCOMPARE(h.cap.quality(), QStringLiteral("standard"));
    h.cap.setQuality(QStringLiteral("standard"));
    h.cap.setQuality(QStringLiteral("nope"));
    QCOMPARE(h.cap.quality(), QStringLiteral("standard"));
    QCOMPARE(h.cap.backLabel(), QStringLiteral("Back"));
}

void TstCaptureController::emptyBytesAndEmptyRootDoNotToastSaved()
{
    Harness h;
    h.media.voiceBytes.clear();
    h.cap.startVoice();
    h.cap.stopVoice();
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(h.cap.toast() != QStringLiteral("Saved to you only."));

    Harness h2;
    FileCaptureIndex empty(QString(), h2.platform);
    h2.cap.setIndex(&empty);
    h2.cap.startVoice();
    h2.cap.stopVoice();
    QVERIFY(h2.cap.toast() != QStringLiteral("Saved to you only."));

    Harness h3;
    h3.cap.setMediaRoot(QString());
    h3.cap.startVoice();
    h3.cap.stopVoice();
    QVERIFY(h3.index.listVisible().isEmpty());

    Harness h4;
    h4.cap.setIndex(nullptr);
    h4.cap.startVoice();
    h4.cap.stopVoice();
    QVERIFY(h4.cap.toast() != QStringLiteral("Saved to you only."));

    Harness h5;
    h5.cap.setSources(&h5.media, nullptr, &h5.location, &h5.storage);
    h5.cap.startVoice();
    h5.cap.stopVoice();
    QCOMPARE(h5.index.listVisible().size(), 1);

    SystemClockSource sys;
    QVERIFY(sys.utcNow().isValid());
    QVERIFY(sys.wallNow().isValid());
}

void TstCaptureController::idleNoOpsAndNullSources()
{
    Harness h;
    h.cap.stopVoice();
    h.cap.stopVideo();
    h.cap.lockVoice();
    QVERIFY(!h.cap.voiceLocked());
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));

    h.cap.startVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    h.cap.startVoice();
    h.cap.lockVoice();
    h.cap.lockVoice();
    QVERIFY(h.cap.voiceLocked());
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    h.cap.startVideo();
    h.cap.stopVoice();

    CaptureController bare(nullptr);
    QCOMPARE(bare.level(), 0.0);
    bare.setSources(nullptr, nullptr, nullptr, nullptr);
    bare.startVoice();
    QCOMPARE(bare.state(), QStringLiteral("denied"));
    QCOMPARE(bare.toast(), QStringLiteral("Need the mic"));
    bare.takePhoto();
    QCOMPARE(bare.toast(), QStringLiteral("Need the camera"));
    bare.startVideo();
    QCOMPARE(bare.toast(), QStringLiteral("Need the camera"));
    bare.openCamera();
    QCOMPARE(bare.state(), QStringLiteral("preview"));
}

void TstCaptureController::locationCopiedOntoRow()
{
    Harness h;
    h.location.setCoords(CaptureCoords{44.65, -63.57});
    h.location.setAccuracyM(12.0);
    h.location.setPlaceName(QStringLiteral("Halifax"));
    h.cap.startVoice();
    h.cap.stopVoice();
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.coords.has_value());
    QCOMPARE(row.coords->lat, 44.65);
    QCOMPARE(row.placeName, QStringLiteral("Halifax"));
    QCOMPARE(row.fixAccuracyM, 12.0);
}

void TstCaptureController::recentModelGuardsAndRoles()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    QAbstractItemModel *model = h.cap.recentModel();
    QVERIFY(model->roleNames().contains(CaptureRecentModel::KindRole));
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);
    QVERIFY(!model->data(QModelIndex()).isValid());
    QVERIFY(!model->index(0, 0).data(Qt::DisplayRole).isValid());
    QCOMPARE(model->index(0, 0).data(CaptureRecentModel::PathRole).toString().isEmpty(),
             false);
    QVERIFY(!model->index(0, 0).data(CaptureRecentModel::WallAtRole).toString().isEmpty());
    QVERIFY(!model->index(0, 0).data(CaptureRecentModel::IdRole).toString().isEmpty());
    QCOMPARE(model->index(0, 0).data(CaptureRecentModel::DayDateRole).toString(),
             QStringLiteral("2026-09-28"));
}

void TstCaptureController::emptyAppStateKeepsFirstUseToast()
{
    Harness h;
    h.cap.setAppStatePath(QString());
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
}

void TstCaptureController::noPlatformUsesStubDeviceId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    CaptureController cap(nullptr);
    cap.setIndex(&index);
    cap.setSources(&media, &clock, &location, &storage);
    cap.setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
    cap.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
    cap.startVoice();
    cap.stopVoice();
    QCOMPARE(index.listVisible().at(0).deviceLocalId,
             stubPlatformServices()->deviceId());
}

void TstCaptureController::fakeSourceEdgesAndWriteFailures()
{
    Harness h;
    h.media.setMicDenied(true);
    QVERIFY(!h.media.permitted(MediaKind::Voice));
    QVERIFY(!h.media.start(MediaKind::Voice));
    MediaTake take;
    QVERIFY(!h.media.stop(&take));
    h.media.setMicDenied(false);
    h.media.setCameraDenied(true);
    QVERIFY(!h.media.captureStill(&take));
    h.media.setCameraDenied(false);
    QVERIFY(h.media.start(MediaKind::Voice));
    QVERIFY(h.media.stop(nullptr));

    h.cap.openCamera();
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));

    FakeClockSource badClock;
    badClock.wall = QDateTime();
    h.cap.setSources(&h.media, &badClock, &h.location, &h.storage);
    h.cap.setDayStamp(dayStampFrom(nullptr));
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().last().path.left(7), QStringLiteral("undated"));

    const QString blocker = QDir(h.tmp.path()).filePath(QStringLiteral("blocker"));
    QFile file(blocker);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(file.write("x") == 1);
    file.close();
    const int before = h.index.listVisible().size();
    h.cap.setMediaRoot(blocker);
    h.index.root = blocker;
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().size(), before);
}

void TstCaptureController::consecutiveSameToastsStillNotify()
{
    Harness h;
    QSignalSpy spy(&h.cap, &CaptureController::toastChanged);
    h.cap.startVoice();
    h.cap.stopVoice();
    h.cap.takePhoto();
    QCOMPARE(h.cap.toast(), QStringLiteral("Photo saved"));
    const int afterFirstPhoto = spy.count();
    QVERIFY(afterFirstPhoto > 0);
    h.cap.takePhoto();
    QCOMPARE(h.cap.toast(), QStringLiteral("Photo saved"));
    QVERIFY(spy.count() > afterFirstPhoto);
}

void TstCaptureController::openCameraDoesNotAbandonLockedVoice()
{
    Harness h;
    h.cap.startVoice();
    h.cap.lockVoice();
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QVERIFY(h.cap.voiceLocked());
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("voice"));
    QVERIFY(QFileInfo::exists(h.mediaFileFor(h.index.listVisible().at(0))));
}

void TstCaptureController::firstUseCappedVideoKeepsPrivacyToast()
{
    Harness h;
    h.media.setClipCapped(true);
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("video"));
}

void TstCaptureController::importPhotosToastsFirstUseAndPhotoSaved()
{
    Harness h;
    FakePhotoPicker picker;
    PickedPhoto first;
    first.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9");
    first.filename = QStringLiteral("a.jpg");
    picker.photos = {first};
    h.cap.setPicker(&picker);
    h.cap.importPhotos();
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).source, QStringLiteral("imported"));

    PickedPhoto second;
    second.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9X");
    second.filename = QStringLiteral("b.jpg");
    picker.photos = {second};
    h.cap.importPhotos();
    QCOMPARE(h.cap.toast(), QStringLiteral("Photo saved"));
    QCOMPARE(h.index.listVisible().size(), 2);

    picker.photos = {second};
    h.cap.importPhotos();
    QVERIFY(h.cap.toast() != QStringLiteral("Photo saved"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Already imported"));
    QCOMPARE(h.index.listVisible().size(), 2);

    const QString firstId = h.index.listVisible().at(0).id;
    QVERIFY(h.index.confirmTrash(firstId));
    picker.photos = {first};
    h.cap.importPhotos();
    QVERIFY(h.cap.toast() != QStringLiteral("Photo saved"));
    QVERIFY(h.cap.toast() != QStringLiteral("Already imported"));
    QCOMPARE(h.index.listVisible().size(), 1);
}


void TstCaptureController::importPhotosToDayStampsThatDay()
{
    Harness h;
    FakePhotoPicker picker;
    PickedPhoto shot;
    shot.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9") + QByteArrayLiteral("DAY");
    shot.filename = QStringLiteral("day.jpg");
    picker.photos = {shot};
    h.cap.setPicker(&picker);
    h.cap.importPhotosToDay(QStringLiteral("2026-09-20"));
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).dayDate, QStringLiteral("2026-09-20"));
}


void TstCaptureController::importPhotosToDayGuardsEmptyAndBusy()
{
    Harness h;
    h.cap.importPhotosToDay(QString());
    QCOMPARE(h.index.listVisible().size(), 0);

    h.cap.importPhotosToDay(QStringLiteral("   "));
    QCOMPARE(h.index.listVisible().size(), 0);

    // No picker: early return, no ingest.
    h.cap.setPicker(nullptr);
    const QString before = h.cap.toast();
    h.cap.importPhotosToDay(QStringLiteral("2026-09-20"));
    QCOMPARE(h.cap.toast(), before);
    QCOMPARE(h.index.listVisible().size(), 0);

    // Busy recording: importPhotosToDay refuses without calling pick.
    FakePhotoPicker picker;
    PickedPhoto shot;
    shot.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9") + QByteArrayLiteral("BUSY");
    shot.filename = QStringLiteral("busy.jpg");
    picker.photos = {shot};
    h.cap.setPicker(&picker);
    h.cap.startVoice();
    h.cap.importPhotosToDay(QStringLiteral("2026-09-20"));
    QCOMPARE(picker.pickCount, 0);
    QCOMPARE(h.index.listVisible().size(), 0);
    h.cap.stopVoice();
}

void TstCaptureController::importPhotosToDayCopiesTheMatchingBinderDay()
{
    Harness h;
    TripWindow window;
    BinderDay day;
    day.date = QDate(2026, 9, 20);
    day.id = QStringLiteral("day_halifax");
    day.shipOffsetMin = -180;
    window.days.append(day);
    h.cap.setTripWindow(window);

    FakePhotoPicker picker;
    PickedPhoto shot;
    shot.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9") + QByteArrayLiteral("BIND");
    shot.filename = QStringLiteral("bind.jpg");
    picker.photos = {shot};
    h.cap.setPicker(&picker);
    h.cap.importPhotosToDay(QStringLiteral("2026-09-20"));
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.dayDate, QStringLiteral("2026-09-20"));
    QCOMPARE(row.dayId, QStringLiteral("day_halifax"));
    QVERIFY(row.shipOffsetMin.has_value());
    QCOMPARE(*row.shipOffsetMin, -180);
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
}


void TstCaptureController::importStorageFullAfterHitsStillRefreshes()
{
    Harness h;
    FakePhotoPicker picker;
    h.storage.setMaxBytes(8);
    PickedPhoto a;
    a.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9");
    a.filename = QStringLiteral("a.jpg");
    PickedPhoto b;
    b.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9") + QByteArrayLiteral("B");
    b.filename = QStringLiteral("b.jpg");
    PickedPhoto c;
    c.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9") + QByteArrayLiteral("CCCCC");
    c.filename = QStringLiteral("c.jpg");
    picker.photos = {a, b, c};
    h.cap.setPicker(&picker);
    h.cap.importPhotos();
    QCOMPARE(h.cap.toast(), QStringLiteral("Storage is low"));
    QCOMPARE(h.cap.state(), QStringLiteral("full"));
    QCOMPARE(h.index.listVisible().size(), 2);
    QCOMPARE(h.cap.recentModel()->rowCount(), 2);
}

void TstCaptureController::toastSentencesWalkTheOutcomeTable()
{
    // Seam spec §2.5 outcome sentences, walked per kind at the controller so
    // the toast coverage is auditable as one table. Every sentence is
    // authored in C++ (QML carries no literals - qmlCarriesNoToastLiterals).
    struct FailVideo : FakeMediaSource {
        bool permitted(MediaKind kind) const override
        {
            if (kind == MediaKind::Video)
                return false;
            return FakeMediaSource::permitted(kind);
        }
    };

    // Photo: refusal, stall, discard, saved, could-not-save.
    {
        Harness h;
        h.media.setCameraDenied(true);
        h.cap.takePhoto();
        QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    }
    {
        Harness h;
        h.media.setPendingStop(true);
        h.cap.takePhoto();
        QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("denied"), 20000);
        QCOMPARE(h.cap.toast(), QStringLiteral("Camera stalled"));
    }
    {
        Harness h;
        h.media.setPendingStop(true);
        h.cap.takePhoto();
        QCOMPARE(h.cap.state(), QStringLiteral("saving"));
        h.cap.closeCamera();
        QCOMPARE(h.cap.toast(), QStringLiteral("Capture discarded"));
    }
    {
        Harness h;
        h.cap.takePhoto();
        h.cap.takePhoto();
        QCOMPARE(h.cap.toast(), QStringLiteral("Photo saved"));
    }
    {
        Harness h;
        h.index.failNextAppend = true;
        h.cap.takePhoto();
        QCOMPARE(h.cap.toast(), QStringLiteral("Could not save"));
    }

    // Video: refusal, saved, clip limit, could-not-save.
    {
        Harness h;
        FailVideo videoBlind;
        h.cap.setSources(&videoBlind, &h.clock, &h.location, &h.storage);
        h.cap.startVideo();
        QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    }
    {
        Harness h;
        h.cap.startVoice();
        h.cap.stopVoice();
        h.cap.startVideo();
        h.cap.stopVideo();
        QCOMPARE(h.cap.toast(), QStringLiteral("Video saved"));
    }
    {
        Harness h;
        h.cap.startVoice();
        h.cap.stopVoice();
        h.media.setClipCapped(true);
        h.cap.startVideo();
        h.cap.stopVideo();
        QCOMPARE(h.cap.toast(), QStringLiteral("Clip limit 3 min"));
    }
    {
        Harness h;
        h.cap.startVoice();
        h.cap.stopVoice();
        h.index.failNextAppend = true;
        h.cap.startVideo();
        h.cap.stopVideo();
        QCOMPARE(h.cap.toast(), QStringLiteral("Could not save"));
    }

    // Voice: refusal, saved, could-not-save. The stalled leg ("Need the mic"
    // at the backstop) is pinned by tst_capture_voice voiceTakeLost marker.
    {
        Harness h;
        h.media.setMicDenied(true);
        h.cap.startVoice();
        QCOMPARE(h.cap.toast(), QStringLiteral("Need the mic"));
    }
    {
        Harness h;
        h.cap.startVoice();
        h.cap.stopVoice();
        QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
        h.cap.startVoice();
        h.cap.stopVoice();
        QCOMPARE(h.cap.toast(), QStringLiteral("Voice saved"));
    }
    {
        Harness h;
        h.index.failNextAppend = true;
        h.cap.startVoice();
        h.cap.stopVoice();
        QCOMPARE(h.cap.toast(), QStringLiteral("Could not save"));
    }
}

void TstCaptureController::recordingCloseLegsStaySilent()
{
    // Seam spec §2.5 / §4.7 recording-Close asymmetries are deliberate until
    // §7 rules: video mid-clip Close aborts and discards with NO sentence;
    // voice mid-recording Close refuses silently. These asserts make a
    // future sentence addition a visible diff, not a silent omit.
    {
        Harness h;
        h.cap.startVoice();
        h.cap.stopVoice();
        const QString before = h.cap.toast();
        QVERIFY(!before.isEmpty());
        h.cap.openCamera();
        h.cap.startVideo();
        QCOMPARE(h.cap.state(), QStringLiteral("recording"));
        h.cap.closeCamera();
        QCOMPARE(h.cap.state(), QStringLiteral("idle"));
        QVERIFY(!h.cap.cameraOpen());
        QCOMPARE(h.cap.toast(), before);
        QVERIFY(h.index.listVisible().size() == 1);
    }
    {
        Harness h;
        h.cap.startVoice();
        QCOMPARE(h.cap.state(), QStringLiteral("recording"));
        const QString before = h.cap.toast();
        h.cap.closeCamera();
        QCOMPARE(h.cap.state(), QStringLiteral("recording"));
        QCOMPARE(h.cap.toast(), before);
        QVERIFY(h.index.listVisible().isEmpty());
        h.cap.stopVoice();
        QCOMPARE(h.index.listVisible().size(), 1);
    }
}

void TstCaptureController::qmlCarriesNoToastLiterals()
{
    // Seam spec §4.1: every toast sentence is authored in C++ only; QML reads
    // Capture.toast (cameraToast) and renders it. The sweep walks the QML
    // trees for the §2.5 sentences; "Recording" is omitted on purpose - it
    // is too generic to grep for.
    static const char *kSentences[] = {
        "Photo saved", "Voice saved", "Video saved", "Clip limit 3 min",
        "Could not save", "Camera stalled", "Capture discarded",
        "Need the camera", "Need the mic", "Saved to you only.",
        "Storage is low",
    };
    const QString roots[] = {
        QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("client/qml")),
        QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("app/qml")),
        QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("features")),
    };
    for (const QString &root : roots) {
        QDirIterator it(root, QStringList() << QStringLiteral("*.qml"),
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            if (path.contains(QStringLiteral("/tests/")))
                continue;
            const QByteArray qml = readRaw(path);
            for (const char *sentence : kSentences)
                QVERIFY2(!qml.contains(sentence),
                         qPrintable(QStringLiteral("toast literal in QML: %1: %2")
                                        .arg(path, QString::fromUtf8(sentence))));
        }
    }
}

QTEST_MAIN(TstCaptureController)
#include "tst_capture_controller.moc"
