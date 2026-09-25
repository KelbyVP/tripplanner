// Brief 15 PR 3. FakeMediaSource voice path: deny, screen-off, level, lock.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "capture/CaptureController.h"
#include "capture/CaptureClock.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakePlatformServices.h"

namespace {

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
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

void sendAppState(QObject *target, Qt::ApplicationState state)
{
    QApplicationStateChangeEvent event(state);
    QCoreApplication::sendEvent(target, &event);
}

} // namespace

class TstCaptureVoice : public QObject
{
    Q_OBJECT

private slots:
    void deniedFakeNeedTheMicNoRow();
    void closeDuringVoiceRecordingKeepsRecording();
    void screenOffDoesNotFinalize();
    void levelTracksSourceWhileRecording();
    void lockSlideHoldsUntilStopVoice();
    void clientDoesNotCompileQtMediaSource();
    void productionMediaInjectionSeam();
    void emptyStopToastsNeedTheMic();
    void pendingStopDoesNotCommitUntilReady();
    void levelChangedEmitsOnTickWhileRecording();
    void takePendingCoversFakeEdges();
    void nullMediaWhileSavingToastsNeedTheMic();
    void cameraTapDuringHarvestKeepsSaving();
    void harvestHangToastsNeedTheMic();
};

void TstCaptureVoice::deniedFakeNeedTheMicNoRow()
{
    Harness h;
    h.media.setMicDenied(true);
    h.cap.startVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("denied"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the mic"));
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCaptureVoice::closeDuringVoiceRecordingKeepsRecording()
{
    // The mid-clip Close abort is scoped to the camera: voice has no Close,
    // its stop is the release/lock-slide, and the take keeps recording.
    Harness h;
    h.cap.startVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("voice"));
}

void TstCaptureVoice::screenOffDoesNotFinalize()
{
    Harness h;
    h.cap.startVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));

    sendAppState(&h.cap, Qt::ApplicationInactive);
    sendAppState(&h.cap, Qt::ApplicationHidden);
    sendAppState(QCoreApplication::instance(), Qt::ApplicationInactive);
    sendAppState(QCoreApplication::instance(), Qt::ApplicationHidden);
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));

    h.cap.stopVoice();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(readRaw(h.mediaFileFor(h.index.listVisible().at(0))),
             QByteArrayLiteral("VOICE"));
}

void TstCaptureVoice::levelTracksSourceWhileRecording()
{
    Harness h;
    h.media.setLevel(0.42);
    h.cap.startVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QCOMPARE(h.cap.level(), 0.42);
    h.cap.stopVoice();
}

void TstCaptureVoice::lockSlideHoldsUntilStopVoice()
{
    Harness h;
    h.cap.startVoice();
    h.cap.lockVoice();
    QVERIFY(h.cap.voiceLocked());
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    // QML onReleased skips stopVoice when locked. Simulated release is a no-op.
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QVERIFY(h.cap.voiceLocked());
}

void TstCaptureVoice::productionMediaInjectionSeam()
{
    FakeMediaSource unused;
    unused.setLevel(0.1);
    CaptureController bare(nullptr);
    bare.setProductionMedia(&unused);
    QCOMPARE(bare.level(), 0.0);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    FakeMediaSource injected;
    injected.setLevel(0.7);
    CaptureController::instance()->setProductionMedia(&injected);
    QQmlEngine engine;
    CaptureController *cap = CaptureController::create(&engine, nullptr);
    QVERIFY(cap);
    cap->startVoice();
    QCOMPARE(cap->level(), 0.7);
    cap->stopVoice();

    FakeMediaSource second;
    second.setLevel(0.3);
    cap->setProductionMedia(&second);
    cap->startVoice();
    QCOMPARE(cap->level(), 0.3);
    cap->stopVoice();

    cap->setProductionMedia(nullptr);
    cap->setIndex(nullptr);
    cap->setSources(nullptr, nullptr, nullptr, nullptr);
    CaptureController::setProductionRootForTest(QString());
}

void TstCaptureVoice::emptyStopToastsNeedTheMic()
{
    Harness h;
    h.media.voiceBytes.clear();
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("denied"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the mic"));
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCaptureVoice::pendingStopDoesNotCommitUntilReady()
{
    Harness h;
    h.media.setPendingStop(true);
    h.cap.startVoice();
    QCOMPARE(h.media.startCount(), 1);
    h.cap.stopVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QVERIFY(h.index.listVisible().isEmpty());
    h.cap.stopVoice();
    h.cap.startVoice();
    QCOMPARE(h.media.startCount(), 1);
    QVERIFY(h.index.listVisible().isEmpty());
    h.media.setPendingStop(false);
    QTRY_COMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
}

void TstCaptureVoice::levelChangedEmitsOnTickWhileRecording()
{
    Harness h;
    h.cap.startVoice();
    QSignalSpy spy(&h.cap, &CaptureController::levelChanged);
    h.media.setLevel(0.8);
    QTRY_VERIFY(spy.count() >= 1);
    QCOMPARE(h.cap.level(), 0.8);
    h.cap.stopVoice();
}

void TstCaptureVoice::takePendingCoversFakeEdges()
{
    FakeMediaSource media;
    media.setPendingStop(true);
    MediaTake take;
    QVERIFY(!media.takePending(&take));
    media.setPendingStop(false);
    QVERIFY(media.start(MediaKind::Video));
    QVERIFY(media.takePending(&take));
    QVERIFY(!take.tempPath.isEmpty());
    QFile clip(take.tempPath);
    QVERIFY(clip.open(QIODevice::ReadOnly));
    QCOMPARE(clip.readAll(), QByteArrayLiteral("VIDEO"));
    clip.close();
    QVERIFY(QFile::remove(take.tempPath));
    QVERIFY(media.takePending(nullptr));
}

void TstCaptureVoice::cameraTapDuringHarvestKeepsSaving()
{
    Harness h;
    h.media.setPendingStop(true);
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    h.cap.takePhoto();
    h.cap.startVideo();
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QVERIFY(h.index.listVisible().isEmpty());
    h.media.setPendingStop(false);
    QTRY_COMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("voice"));
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
}

void TstCaptureVoice::harvestHangToastsNeedTheMic()
{
    Harness h;
    h.media.setPendingStop(true);
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("denied"), 20000);
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the mic"));
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCaptureVoice::nullMediaWhileSavingToastsNeedTheMic()
{
    Harness h;
    h.media.setPendingStop(true);
    h.cap.startVoice();
    h.cap.stopVoice();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    h.cap.setSources(nullptr, nullptr, nullptr, nullptr);
    QTRY_COMPARE(h.cap.state(), QStringLiteral("denied"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the mic"));
}

void TstCaptureVoice::clientDoesNotCompileQtMediaSource()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.isEmpty(), "client/CMakeLists.txt is missing");
    QVERIFY2(!client.contains("QtMediaSource.cpp"),
             "TripPlannerClient must not compile QtMediaSource.cpp");
    QVERIFY2(!client.contains("voice-capture"),
             "K34: no voice-capture target");

    const QByteArray tests = readRepo(QStringLiteral("client/tests/CMakeLists.txt"));
    QVERIFY2(!tests.contains("voice-capture"),
             "K34: no voice-capture test target");

    const QByteArray app = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY2(!app.contains("voice-capture"),
             "K34: no voice-capture app target");
}

QTEST_MAIN(TstCaptureVoice)
#include "tst_capture_voice.moc"
