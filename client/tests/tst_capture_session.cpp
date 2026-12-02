// PR 5 D2. CaptureSession owns recording, harvest, commit, idle face walk.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QTemporaryDir>

#include "JsonFileStore.h"
#include "capture/CaptureClock.h"
#include "capture/CaptureController.h"
#include "support/FakeCaptureSources.h"
#include "capture/CaptureKindTable.h"
#include "capture/CaptureSession.h"
#include "fake/CaptureLogSpy.h"
#include "faces/FaceIndex.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeFaceBackend.h"
#include "fake/FakePlatformServices.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QByteArray captureTreeBlob()
{
    const QString root =
        QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("client/capture"));
    QByteArray blob;
    QDirIterator it(root, QStringList() << QStringLiteral("*.cpp")
                                       << QStringLiteral("*.h"),
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QFile file(it.next());
        if (file.open(QIODevice::ReadOnly | QIODevice::Text))
            blob += file.readAll();
    }
    return blob;
}

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    CaptureRecentModel recent;
    CaptureSession session;

    Harness()
    {
        session.setRecent(&recent);
        session.setIndex(&index);
        session.setPlatform(&platform);
        session.setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        session.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        session.setSources(&media, &clock, &location, &storage);
        DayIdentityRow day;
        day.date = QDate(2026, 9, 28);
        day.id = QStringLiteral("day_02");
        day.portName = QStringLiteral("Halifax");
        day.segmentTimeOffsetMin = 0;
        session.setDayStamp(dayStampFrom(&day));
    }
};

} // namespace

class TstCaptureSession : public QObject
{
    Q_OBJECT

private slots:
    void bareSessionPublishesZeroRankedOffers();
    void sessionOwnsVoiceCommitWithoutController();
    void indexIdleCallsIndexVisible();
    void commitTakeHasNoDetectOrIndexIdle();
    void controllerLosesTickCommitAndRankBodies();
    void qmlCaptureTakeImportNamesUnchanged();
    void noVideoLibraryOrSpeechCaptureType();
    void parkRefusalOutcomeThreeAtSessionLevel();
    void takeLostMarkerEmitsAtSessionLevel();
    void persistFirstUseKeepsSiblingKeys();
};

void TstCaptureSession::bareSessionPublishesZeroRankedOffers()
{
    CaptureController cap(nullptr);
    cap.notePositionFix();
    cap.scanOnOpen();
    QCOMPARE(cap.rankedOffers().size(), 0);
}

void TstCaptureSession::sessionOwnsVoiceCommitWithoutController()
{
    Harness h;
    h.session.startVoice();
    QCOMPARE(h.session.state(), QStringLiteral("recording"));
    h.session.stopVoice();
    QCOMPARE(h.session.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("voice"));
    QVERIFY(h.recent.rowCount() >= 1);
}

void TstCaptureSession::indexIdleCallsIndexVisible()
{
    Harness h;
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 8;
    box.h = 8;
    det.next = {box};
    FaceIndex idx(h.tmp.path(), QStringLiteral("scope-a"));
    idx.setDetector(&det);
    h.session.setFaceIndex(&idx);
    h.session.takePhoto();
    QCOMPARE(det.calls, 0);
    h.session.indexIdle();
    QVERIFY(det.calls > 0);

    const QByteArray session = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
    const int idleAt = session.indexOf("void CaptureSession::indexIdle");
    QVERIFY(idleAt >= 0);
    const int nextFn = session.indexOf("\nvoid CaptureSession::", idleAt + 10);
    const QByteArray idleBody = session.mid(idleAt, nextFn - idleAt);
    QVERIFY2(idleBody.contains("indexVisible"),
             "CaptureSession::indexIdle must call FaceIndex::indexVisible");
    QVERIFY2(!idleBody.contains("readAll"),
             "the visible walk lives on FaceIndex::indexVisible");
}

void TstCaptureSession::commitTakeHasNoDetectOrIndexIdle()
{
    const QByteArray session = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
    const int commitAt = session.indexOf("commitTake");
    QVERIFY(commitAt >= 0);
    const int nextFn = session.indexOf("\nvoid CaptureSession::", commitAt + 10);
    const QByteArray commitBody = session.mid(commitAt, nextFn - commitAt);
    QVERIFY2(!commitBody.contains("indexIdle"), "commitTake must not call indexIdle");
    QVERIFY2(!commitBody.contains("indexVisible"), "commitTake must not call indexVisible");
    QVERIFY2(!commitBody.contains("detect("), "commitTake must not call detect");
    QVERIFY2(commitBody.contains("sha256File(take.tempPath)"),
             "video hashes the temp before commitFile");
    QVERIFY2(commitBody.contains("srcPath"), "video commitFile must pass srcPath");
}

void TstCaptureSession::controllerLosesTickCommitAndRankBodies()
{
    const QByteArray ctrl = readRepo(QStringLiteral("client/capture/CaptureController.cpp"));
    QVERIFY2(ctrl.count('\n') < 500, "Capture facade stays well under 1000 lines");
    QVERIFY2(!ctrl.contains("rankNeedsDay"), "rankNeedsDay left the controller");
    QVERIFY2(!ctrl.contains("offerToNeedsItem"), "offerToNeedsItem left the controller");
    QVERIFY2(!ctrl.contains("secsTo"), "clip remaining is not wall secsTo");
    QVERIFY2(!ctrl.contains("LibraryScan scan"), "LibraryScan stack object left the controller");
    QVERIFY2(!ctrl.contains("scan.setScanner(m_scanner)"),
             "eight scan.setScanner lines left the controller");
    QVERIFY2(!ctrl.contains("void CaptureController::onCaptureTick"),
             "onCaptureTick body is not on the controller");
    QVERIFY2(!ctrl.contains("bool CaptureController::commitTake"),
             "commitTake body is not on the controller");
    QVERIFY2(!ctrl.contains("void CaptureController::rankScanOffers"),
             "rankScanOffers body is not on the controller");
    QVERIFY2(!ctrl.contains("m_saveTicks"), "harvest wait left the controller");
    const QByteArray session = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
    QVERIFY2(session.contains("void CaptureSession::onCaptureTick"),
             "CaptureSession owns onCaptureTick");
    QVERIFY2(session.contains("bool CaptureSession::commitTake"),
             "CaptureSession owns commitTake");
    QVERIFY2(session.contains("CaptureKindTable::backstopTicks(m_saveKind)"),
             "the backstop limit is a kind-table row (photo 150 x 50 ms;"
             " voice/video keep 300 x 50 ms - numbers unchanged)");
    QCOMPARE(CaptureKindTable::backstopTicks(QStringLiteral("photo")), 150);
    QCOMPARE(CaptureKindTable::backstopTicks(QStringLiteral("video")), 300);
    QCOMPARE(CaptureKindTable::backstopTicks(QStringLiteral("voice")), 300);
    QCOMPARE(CaptureKindTable::captureTickMs(), 50);
    QCOMPARE(CaptureKindTable::clipCapMs(), 180000);
    QVERIFY2(session.contains("retryStill()"),
             "the session asks every kind once before the backstop discards;"
             " non-photo sources answer default-false and abort identically");
    QVERIFY2(session.contains("m_stillRetried"),
             "the re-request is one-shot; a second stall aborts as before");
    QVERIFY2(session.contains("// seam-inventory L4")
                 && session.contains("// seam-inventory L10"),
             "the static kind-check's blessed spine legs keep their"
             " seam-inventory markers (L4 transcript, L10 saving-dismiss)");
    QVERIFY2(session.contains("sample()"), "clip remaining reads sample()");
    QVERIFY2(session.contains("m_media->setQuality"),
             "quality must reach the source before start(Video)");
}

void TstCaptureSession::qmlCaptureTakeImportNamesUnchanged()
{
    const QByteArray camera = readRepo(QStringLiteral("client/qml/capture/CameraView.qml"));
    const QByteArray screen = readRepo(QStringLiteral("client/qml/CaptureScreen.qml"));
    const QByteArray sheet = readRepo(QStringLiteral("client/qml/capture/ImportSheet.qml"));
    const QByteArray bar = readRepo(QStringLiteral("features/today/qml/CaptureBar.qml"));
    QVERIFY2(camera.contains("Capture.takePhoto()"), "K16 Capture.takePhoto stays");
    QVERIFY2(camera.contains("Capture.startVideo()"), "K16 Capture.startVideo stays");
    QVERIFY2(camera.contains("Capture.stopVideo()"), "K16 Capture.stopVideo stays");
    QVERIFY2(screen.contains("Capture.openImport()"), "K16 Capture.openImport stays");
    QVERIFY2(sheet.contains("Capture.importPhotos()"), "K16 Capture.importPhotos stays");
    QVERIFY2(bar.contains("Capture.openCamera()"), "K16 Today's camera opens the camera");
    // K18 follow-through / v2 finding 10: Today has no second hold-to-talk -
    // the mic gesture lives only on the Memories take row - and the camera
    // button may stay only if it opens the same camera in photo mode.
    QVERIFY2(!bar.contains("Capture.startVoice()") && !bar.contains("stopVoice()")
                 && !bar.contains("lockVoice()"),
             "K18: Today must not hold-to-talk");
    QVERIFY2(bar.contains("Capture.mode = \"photo\""),
             "Today's camera opens in photo mode");
    QVERIFY2(!camera.contains("CaptureSession."), "QML still talks to Capture");
    QVERIFY2(!screen.contains("CaptureSession."), "QML still talks to Capture");
}

void TstCaptureSession::noVideoLibraryOrSpeechCaptureType()
{
    const QByteArray blob = captureTreeBlob()
        + readRepo(QStringLiteral("client/CMakeLists.txt"))
        + readRepo(QStringLiteral("client/faces/FaceIndex.h"))
        + readRepo(QStringLiteral("client/faces/FaceIndex.cpp"));
    QVERIFY2(!blob.contains("class VideoSource"), "K34: no VideoSource");
    QVERIFY2(!blob.contains("class VideoLibrary"), "K34: no video library");
    QVERIFY2(!blob.contains("video-capture"), "K34: no video-capture target");
    QVERIFY2(!blob.contains("speech-capture"), "K11: no speech-capture type");
    QVERIFY2(!blob.contains("MediaKind::Speech"), "K11: no speech MediaKind");
    QVERIFY2(!readRepo(QStringLiteral("client/capture/CaptureController.h"))
                  .contains("shortlistChips"),
             "Capture has no shortlistChips property");
}

void TstCaptureSession::parkRefusalOutcomeThreeAtSessionLevel()
{
    Harness h;
    CaptureLogSpy spy;
    h.media.setCaptureStillFails(true);
    h.session.takePhoto();
    // Seam spec §2.6 row 1 at the session itself (no controller): plain park
    // refusal lands tip kDenied with the refusal sentence and the refusal
    // marker; the take never enters saving.
    QCOMPARE(h.session.state(), QStringLiteral("denied"));
    QCOMPARE(h.session.toast(), QStringLiteral("Need the camera"));
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(spy.saw("capture take refused kind=photo"));
}

void TstCaptureSession::takeLostMarkerEmitsAtSessionLevel()
{
    Harness h;
    CaptureLogSpy spy;
    h.media.setPendingStop(true);
    h.session.startVoice();
    h.session.stopVoice();
    QCOMPARE(h.session.state(), QStringLiteral("saving"));
    QTRY_COMPARE_WITH_TIMEOUT(h.session.state(), QStringLiteral("denied"), 20000);
    QCOMPARE(h.session.toast(), QStringLiteral("Need the mic"));
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(spy.saw("capture take lost kind=voice timedOut=1"));
}

void TstCaptureSession::persistFirstUseKeepsSiblingKeys()
{
    Harness h;
    const QString path = QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json"));
    QJsonObject prior;
    prior.insert(QStringLiteral("active_trip"), QStringLiteral("trip_halifax"));
    prior.insert(QStringLiteral("schema"), 3);
    prior.insert(QStringLiteral("first_use_done"), false);
    QVERIFY(JsonFileStore::write(path, prior));

    h.session.persistFirstUse();

    QJsonObject after;
    QVERIFY(JsonFileStore::read(path, &after));
    QCOMPARE(after.value(QStringLiteral("first_use_done")).toBool(), true);
    QCOMPARE(after.value(QStringLiteral("active_trip")).toString(),
             QStringLiteral("trip_halifax"));
    QCOMPARE(after.value(QStringLiteral("schema")).toInt(), 3);
    QVERIFY(h.session.firstUseDone());
}

QTEST_MAIN(TstCaptureSession)
#include "tst_capture_session.moc"
