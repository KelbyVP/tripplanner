// Brief 15 PR 5. FakeMediaSource video path: encode, cap, hold, harvest, poster.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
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
        day.shipTimeOffsetMin = 0;
        cap.setDayStamp(dayStampFrom(&day));
    }

    QString mediaFileFor(const CaptureRecord &row) const
    {
        return QDir(QDir(tmp.path()).filePath(QStringLiteral("captures")))
            .filePath(row.path);
    }

    QString posterFileFor(const CaptureRecord &row) const
    {
        return QDir(QDir(tmp.path()).filePath(QStringLiteral("captures")))
            .filePath(row.poster);
    }
};

} // namespace

class TstCaptureVideo : public QObject
{
    Q_OBJECT

private slots:
    void cameraViewExistsAndPinsHoldToVideo();
    void noVideoCaptureLibraryTarget();
    void fakeEncodeCommitWritesPosterAndDuration();
    void smoothRequests60StandardRequests30();
    void clipCapAutoStopsAndKeepsRow();
    void holdToVideoFromPreviewStaysOpen();
    void pendingStopHarvestThenHangToastsNeedTheCamera();
    void startVideoFailFromPreviewStaysPreview();
    void noFourKRequest();
    void appFrameLoaderKeysOnCameraOpen();
    void storageWarnToastsWithoutRefusing();
    void defaultMediaAndStorageSeams();
    void durationCappedAndFloored();
    void clipClockEdges();
    void emptyPosterSkipped();
    void posterWriteFailClearsPath();
    void inFlightPosterDoesNotReplaceVideoBytes();
};

void TstCaptureVideo::cameraViewExistsAndPinsHoldToVideo()
{
    const QString path = QDir(QStringLiteral(TP_REPO_ROOT))
                             .filePath(QStringLiteral("client/qml/capture/CameraView.qml"));
    QVERIFY2(QFileInfo::exists(path), "client/qml/capture/CameraView.qml is missing");
    const QByteArray qml = readRepo(QStringLiteral("client/qml/capture/CameraView.qml"));
    QVERIFY2(!qml.isEmpty(), "CameraView.qml is empty");
    QVERIFY2(qml.contains("import QtMultimedia"), "CameraView must import QtMultimedia");
    QVERIFY2(qml.contains("takePhoto()"), "shutter tap calls Capture.takePhoto()");
    QVERIFY2(qml.contains("startVideo()"), "shutter hold calls Capture.startVideo()");
    QVERIFY2(qml.contains("stopVideo()"), "shutter release calls Capture.stopVideo()");
    QVERIFY2(qml.contains("closeCamera()"), "close calls Capture.closeCamera()");
    QVERIFY2(qml.contains("onPressAndHold"), "hold-to-video is press-and-hold");
    QVERIFY2(qml.contains("Smooth"), "Smooth strip stays");
    QVERIFY2(qml.contains("Standard"), "Standard strip stays");
    QVERIFY2(qml.contains("Photo"), "Photo strip stays");
    QVERIFY2(qml.contains("Video"), "Video strip stays");
    QVERIFY2(!qml.contains("Need the camera"), "no toast literals in QML");
    QVERIFY2(!qml.contains("Video saved"), "no toast literals in QML");
    QVERIFY2(!qml.contains("Clip limit 3 min"), "no toast literals in QML");
    QVERIFY2(!qml.contains("Storage is low"), "no toast literals in QML");
    QVERIFY2(!qml.contains("http://"), "no http:// under qml/capture");
    QVERIFY2(!qml.contains("https://"), "no https:// under qml/capture");
    QVERIFY2(!qml.contains("QNetwork"), "no QNetwork under qml/capture");
    QVERIFY2(!qml.contains("WebSocket"), "no WebSocket under qml/capture");
    QVERIFY2(!qml.contains("PocketBase"), "no PocketBase under qml/capture");
    QVERIFY2(!qml.contains(":8091"), "no :8091 under qml/capture");
}

void TstCaptureVideo::noVideoCaptureLibraryTarget()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    const QByteArray tests = readRepo(QStringLiteral("client/tests/CMakeLists.txt"));
    const QByteArray app = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY2(!client.contains("video-capture"), "K34: no video-capture target");
    QVERIFY2(!client.contains("media-capture"), "K34: no media-capture target");
    QVERIFY2(!tests.contains("video-capture"), "K34: no video-capture test target");
    QVERIFY2(!app.contains("video-capture"), "K34: no video-capture app target");
    QVERIFY2(!client.contains("QtMediaSource.cpp"),
             "TripPlannerClient must not compile QtMediaSource.cpp");
    QVERIFY2(!client.contains("Qt6::Multimedia"),
             "TripPlannerClient must not link Qt6::Multimedia");
}

void TstCaptureVideo::fakeEncodeCommitWritesPosterAndDuration()
{
    Harness h;
    h.media.posterJpeg = QByteArrayLiteral("POSTERJPEG");
    h.media.encodedDurationMs = 1500;
    h.cap.startVoice();
    h.cap.stopVoice();
    h.cap.startVideo();
    QCOMPARE(h.media.requestedWidth, 1920);
    QCOMPARE(h.media.requestedHeight, 1080);
    QVERIFY(h.media.audioTrack);
    h.cap.stopVideo();
    QCOMPARE(h.index.listVisible().size(), 2);
    const CaptureRecord row = h.index.listVisible().last();
    QCOMPARE(row.kind, QStringLiteral("video"));
    QCOMPARE(row.mime, QStringLiteral("video/mp4"));
    QCOMPARE(row.backup, QStringLiteral("local_only"));
    QVERIFY(row.path.endsWith(QStringLiteral(".mp4")));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("VIDEO"));
    QVERIFY2(!row.poster.isEmpty(), "video commit must set poster path");
    QVERIFY2(QFileInfo::exists(h.posterFileFor(row)), "poster file must exist");
    QCOMPARE(readRaw(h.posterFileFor(row)), QByteArrayLiteral("POSTERJPEG"));
    QVERIFY(row.durationMs > 0);
    QVERIFY(row.durationMs <= 180000);
    QCOMPARE(row.durationMs, 1500);
    QCOMPARE(h.cap.toast(), QStringLiteral("Video saved"));
}

void TstCaptureVideo::smoothRequests60StandardRequests30()
{
    Harness h;
    QCOMPARE(h.cap.quality(), QStringLiteral("smooth"));
    h.cap.startVideo();
    QCOMPARE(h.media.lastQuality, QStringLiteral("smooth"));
    QCOMPARE(h.media.requestedFps, 60);
    h.cap.stopVideo();
    h.cap.setQuality(QStringLiteral("standard"));
    QCOMPARE(h.cap.quality(), QStringLiteral("standard"));
    h.cap.startVideo();
    QCOMPARE(h.media.lastQuality, QStringLiteral("standard"));
    QCOMPARE(h.media.requestedFps, 30);
    h.cap.stopVideo();
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/CaptureController.cpp"));
    QVERIFY2(cpp.contains("m_media->setQuality"),
             "quality must reach the source before start(Video)");
}

void TstCaptureVideo::clipCapAutoStopsAndKeepsRow()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QCOMPARE(h.cap.clipRemainS(), 180);
    h.clock.wall = h.clock.wall.addSecs(180);
    QTRY_COMPARE(h.cap.clipRemainS(), 0);
    QCOMPARE(h.cap.toast(), QStringLiteral("Clip limit 3 min"));
    QCOMPARE(h.index.listVisible().last().kind, QStringLiteral("video"));
    QVERIFY(h.cap.state() != QStringLiteral("recording"));
}

void TstCaptureVideo::holdToVideoFromPreviewStaysOpen()
{
    Harness h;
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QVERIFY(h.cap.cameraOpen());
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QVERIFY(h.cap.cameraOpen());
    h.media.setPendingStop(true);
    h.cap.stopVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QVERIFY(h.cap.cameraOpen());
    h.cap.takePhoto();
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QVERIFY(h.cap.cameraOpen());
    h.media.setPendingStop(false);
    QTRY_COMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("video"));
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QVERIFY(h.cap.cameraOpen());
}

void TstCaptureVideo::pendingStopHarvestThenHangToastsNeedTheCamera()
{
    Harness h;
    h.media.setPendingStop(true);
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QVERIFY(h.index.listVisible().isEmpty());
    h.media.setPendingStop(false);
    QTRY_COMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("video"));

    Harness hang;
    hang.media.setPendingStop(true);
    hang.cap.startVideo();
    hang.cap.stopVideo();
    QCOMPARE(hang.cap.state(), QStringLiteral("saving"));
    QTRY_COMPARE(hang.cap.state(), QStringLiteral("denied"));
    QCOMPARE(hang.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(hang.index.listVisible().isEmpty());
}

void TstCaptureVideo::startVideoFailFromPreviewStaysPreview()
{
    struct FailVideo : FakeMediaSource {
        bool permitted(MediaKind kind) const override
        {
            if (kind == MediaKind::Video)
                return false;
            return FakeMediaSource::permitted(kind);
        }
    } videoBlind;

    Harness h;
    h.cap.setSources(&videoBlind, &h.clock, &h.location, &h.storage);
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QVERIFY(h.cap.cameraOpen());
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(h.cap.cameraOpen());
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
    QVERIFY(!h.cap.cameraOpen());
}

void TstCaptureVideo::noFourKRequest()
{
    const QByteArray qml = readRepo(QStringLiteral("client/qml/capture/CameraView.qml"));
    const QByteArray ctrl = readRepo(QStringLiteral("client/capture/CaptureController.cpp"));
    const QByteArray src = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
    QVERIFY2(!qml.contains("3840"), "CameraView must not request 4K");
    QVERIFY2(!qml.contains("2160"), "CameraView must not request 4K");
    QVERIFY2(!ctrl.contains("3840"), "controller must not request 4K");
    QVERIFY2(!ctrl.contains("2160"), "controller must not request 4K");
    QVERIFY2(!src.contains("3840"), "source must not request 4K");
    QVERIFY2(!src.contains("2160"), "source must not request 4K");
}

void TstCaptureVideo::appFrameLoaderKeysOnCameraOpen()
{
    const QByteArray frame = readRepo(QStringLiteral("app/qml/AppFrame.qml"));
    QVERIFY2(frame.contains("Capture.cameraOpen"),
             "CameraView Loader must follow cameraOpen");
    QVERIFY2(!frame.contains("Capture.state === \"preview\""),
             "Loader must not key only on preview");
}

void TstCaptureVideo::storageWarnToastsWithoutRefusing()
{
    Harness h;
    h.storage.setWarn(true);
    h.cap.startVoice();
    h.cap.stopVoice();
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Storage is low"));
    h.cap.stopVideo();
    QCOMPARE(h.index.listVisible().last().kind, QStringLiteral("video"));
}

void TstCaptureVideo::defaultMediaAndStorageSeams()
{
    struct BareMedia : MediaSource {
        bool permitted(MediaKind) const override { return true; }
        bool start(MediaKind) override { return true; }
        bool stop(QByteArray *bytes) override
        {
            if (bytes)
                *bytes = QByteArrayLiteral("VIDEO");
            return true;
        }
        bool captureStill(QByteArray *) override { return false; }
        double level() const override { return 0; }
        bool clipCapped() const override { return false; }
        bool pendingStop() const override { return false; }
        bool takePending(QByteArray *) override { return false; }
    } bare;
    bare.setQuality(QStringLiteral("smooth"));
    QCOMPARE(bare.posterBytes(), QByteArray());
    QCOMPARE(bare.durationMs(), 0);

    struct BareStorage : StorageSource {
        bool canAccept(qint64) const override { return true; }
    } store;
    QVERIFY(store.canAcceptVideo(QStringLiteral("smooth")));
    QVERIFY(!store.shouldWarn());

    CaptureController cap(nullptr);
    cap.setQuality(QStringLiteral("standard"));
    QCOMPARE(cap.quality(), QStringLiteral("standard"));
}

void TstCaptureVideo::durationCappedAndFloored()
{
    Harness h;
    h.media.encodedDurationMs = 200000;
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.index.listVisible().last().durationMs, 180000);

    Harness h2;
    h2.media.encodedDurationMs = -5;
    h2.cap.startVideo();
    h2.cap.stopVideo();
    QCOMPARE(h2.index.listVisible().last().durationMs, 0);
}

void TstCaptureVideo::clipClockEdges()
{
    Harness back;
    back.cap.startVideo();
    QCOMPARE(back.cap.clipRemainS(), 180);
    back.clock.wall = back.clock.wall.addSecs(-10);
    QTest::qWait(120);
    QCOMPARE(back.cap.clipRemainS(), 180);
    back.cap.stopVideo();

    Harness invalid;
    invalid.clock.wall = QDateTime();
    invalid.cap.startVideo();
    QCOMPARE(invalid.cap.state(), QStringLiteral("recording"));
    QTest::qWait(120);
    QCOMPARE(invalid.cap.clipRemainS(), 180);
    invalid.cap.stopVideo();

    Harness noClock;
    noClock.cap.setSources(&noClock.media, nullptr, &noClock.location, &noClock.storage);
    noClock.cap.startVideo();
    QCOMPARE(noClock.cap.state(), QStringLiteral("recording"));
    QCOMPARE(noClock.cap.clipRemainS(), 180);
    noClock.cap.stopVideo();
}

void TstCaptureVideo::emptyPosterSkipped()
{
    Harness h;
    h.media.posterJpeg.clear();
    h.cap.startVideo();
    h.cap.stopVideo();
    QVERIFY(h.index.listVisible().last().poster.isEmpty());
}

void TstCaptureVideo::posterWriteFailClearsPath()
{
    Harness h;
    const QString folder = QDir(h.tmp.path()).filePath(QStringLiteral("captures/2026-09-28"));
    QVERIFY(QDir().mkpath(QFileInfo(folder).absolutePath()));
    QFile blocker(folder);
    QVERIFY(blocker.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(blocker.write("x") == 1);
    blocker.close();
    h.cap.startVideo();
    h.cap.stopVideo();
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCaptureVideo::inFlightPosterDoesNotReplaceVideoBytes()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
    QVERIFY2(!cpp.contains("MediaKind::Video && !pendingStop"),
             "finishStill must not treat Video+pendingStop as a photo harvest");

    Harness h;
    h.media.completeInFlightStill();
    h.media.posterJpeg = QByteArrayLiteral("POSTERJPEG");
    h.media.videoBytes = QByteArrayLiteral("VIDEO");
    h.media.setPendingStop(true);
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    h.media.completeInFlightStill();
    h.media.setPendingStop(false);
    QTRY_COMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("video"));
    QCOMPARE(row.mime, QStringLiteral("video/mp4"));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("VIDEO"));
    QVERIFY(readRaw(h.mediaFileFor(row)) != QByteArrayLiteral("POSTERJPEG"));
    QVERIFY2(!row.poster.isEmpty(), "in-flight still fills poster");
    QCOMPARE(readRaw(h.posterFileFor(row)), QByteArrayLiteral("POSTERJPEG"));
}

QTEST_MAIN(TstCaptureVideo)
#include "tst_capture_video.moc"
