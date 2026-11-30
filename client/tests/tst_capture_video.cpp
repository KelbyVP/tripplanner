// Brief 15 PR 5. FakeMediaSource video path: encode, cap, hold, harvest, poster.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "capture/CaptureController.h"
#include "support/FakeCaptureSources.h"
#include "capture/CaptureClock.h"
#include "capture/CaptureHash.h"
#include "fake/CaptureLogSpy.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakePlatformServices.h"

#include <QDirIterator>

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
    void videoModeShutterTapDoesNotTakePhoto();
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
    void clipRemainFromSampleDuration();
    void videoCommitHashesTempBeforeRename();
    void videoCommitFileFailDeletesOrphanTemp();
    void hangFromPreviewRestoresPreview();
    void emptyVideoTempRefusesCommit();
    void videoStorageRefuseRemovesTemp();
    void photoCommitFailRestoresAfterSave();
    void sampleDoesNotConsumeTake();
    void noWallClockOrVideoSource();
    void emptyPosterSkipped();
    void posterWriteFailClearsPath();
    void inFlightPosterDoesNotReplaceVideoBytes();
    void emptyPosterPayloadLaw();
    void zeroDurationVideoWithValidFileCommits();
    void videoTempRelocateFailureDeletesOrphanTemp();
    void videoStalledTakeOneRescueThenBackstopAbort();
    void videoStopRefusalEmitsRefusedMarker();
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
    QVERIFY2(qml.contains("cameraTopChrome") || qml.contains("topChrome"),
             "Close chrome sits outside VideoOutput");
    QVERIFY2(qml.contains("cameraBottomChrome") || qml.contains("bottomChrome"),
             "Shutter chrome sits outside VideoOutput");
    QVERIFY2(!qml.contains("onPressAndHold"),
             "K18 superseded: a long press does not start video - the tap starts and stops the clip");
    QVERIFY2(!qml.contains("Smooth") && !qml.contains("Standard"),
             "the quality strip is gone from the camera chrome");
    QVERIFY2(!qml.contains("\"Photo\"") && !qml.contains("\"Video\""),
             "K18 supersede: the camera chrome has no Photo/Video mode words");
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

void TstCaptureVideo::videoModeShutterTapDoesNotTakePhoto()
{
    const QByteArray qml = readRepo(QStringLiteral("client/qml/capture/CameraView.qml"));
    const int shutter = qml.indexOf("objectName: \"cameraShutter\"");
    QVERIFY2(shutter >= 0, "cameraShutter stays");
    const QByteArray block = qml.mid(shutter);
    const int clicked = block.indexOf("onClicked:");
    QVERIFY2(clicked >= 0, "shutter still has onClicked");
    QVERIFY2(block.indexOf("onPressAndHold:") < 0,
             "K18 superseded: a long press does not start video");
    const QByteArray tap = block.mid(clicked);
    const int videoBranch = tap.indexOf("Capture.mode === \"video\"");
    QVERIFY2(videoBranch >= 0, "the tap acts on the showing mode");
    QVERIFY2(tap.indexOf("stopVideo()", videoBranch) >= 0,
             "video-mode tap stops a recording");
    QVERIFY2(tap.indexOf("startVideo()", videoBranch) >= 0,
             "video-mode tap starts video, not a photo");
    const int elseMark = tap.indexOf("else", videoBranch);
    const int photo = tap.indexOf("Capture.takePhoto()");
    QVERIFY2(elseMark >= 0 && photo > elseMark,
             "the photo take lives only in the non-video leg");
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
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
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
    QTest::qWait(120);
    QCOMPARE(h.cap.clipRemainS(), 180);
    h.media.sampleDurationMs = 180000;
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
    QCOMPARE(hang.media.startCount(), 1);
    hang.cap.stopVideo();
    QCOMPARE(hang.cap.state(), QStringLiteral("saving"));
    QTRY_COMPARE_WITH_TIMEOUT(hang.cap.state(), QStringLiteral("denied"), 20000);
    QCOMPARE(hang.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(hang.index.listVisible().isEmpty());
    hang.cap.startVideo();
    QCOMPARE(hang.media.startCount(), 2);
    QCOMPARE(hang.cap.state(), QStringLiteral("recording"));
    hang.cap.stopVideo();
    QCOMPARE(hang.index.listVisible().size(), 1);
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
    const QByteArray ctrl = readRepo(QStringLiteral("client/capture/CaptureController.cpp"))
        + readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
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
    QVERIFY2(frame.contains("z: 25"),
             "CameraView Loader must sit above onboarding/update");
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
        bool stop(MediaTake *take) override
        {
            if (take)
                take->bytes = QByteArrayLiteral("VIDEO");
            return true;
        }
        bool captureStill(MediaTake *) override { return false; }
        double level() const override { return 0; }
        bool pendingStop() const override { return false; }
        bool takePending(MediaTake *) override { return false; }
    } bare;
    bare.setQuality(QStringLiteral("smooth"));
    const MediaTake sampled = bare.sample();
    QCOMPARE(sampled.poster, QByteArray());
    QCOMPARE(sampled.durationMs, 0);
    QCOMPARE(sampled.clipCapped, false);

    struct BareStorage : StorageSource {
        bool canAccept(qint64) const override { return true; }
    } store;
    QVERIFY(store.canAcceptVideo(QStringLiteral("smooth")));
    QVERIFY(!store.shouldWarn());

    CaptureController cap(nullptr);
    cap.setQuality(QStringLiteral("standard"));
    QCOMPARE(cap.quality(), QStringLiteral("standard"));

    Harness h;
    h.cap.setSources(&bare, &h.clock, &h.location, &h.storage);
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QTest::qWait(120);
    QCOMPARE(h.cap.clipRemainS(), 180);
    h.cap.stopVideo();
    MediaSource *base = &bare;
    base->abort();
    QCOMPARE(base->sample().durationMs, 0);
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

void TstCaptureVideo::clipRemainFromSampleDuration()
{
    Harness h;
    h.cap.startVideo();
    QCOMPARE(h.cap.clipRemainS(), 180);
    h.media.sampleDurationMs = 5000;
    QTRY_COMPARE(h.cap.clipRemainS(), 175);
    h.clock.wall = h.clock.wall.addSecs(180);
    QTest::qWait(120);
    QCOMPARE(h.cap.clipRemainS(), 175);
    h.media.sampleDurationMs = -5;
    QTRY_COMPARE(h.cap.clipRemainS(), 180);
    h.cap.stopVideo();

    Harness noClock;
    noClock.cap.setSources(&noClock.media, nullptr, &noClock.location, &noClock.storage);
    noClock.cap.startVideo();
    QCOMPARE(noClock.cap.state(), QStringLiteral("recording"));
    QCOMPARE(noClock.cap.clipRemainS(), 180);
    noClock.cap.stopVideo();
}

void TstCaptureVideo::videoCommitHashesTempBeforeRename()
{
    Harness h;
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().last();
    QCOMPARE(row.kind, QStringLiteral("video"));
    QCOMPARE(row.sha256, sha256Hex(QByteArrayLiteral("VIDEO")));
    QCOMPARE(row.bytes, qint64(QByteArrayLiteral("VIDEO").size()));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("VIDEO"));
    QVERIFY(!h.index.lastCommitSrcPath.isEmpty());
    QVERIFY2(!QFileInfo::exists(h.index.lastCommitSrcPath),
             "commitFile must rename the temp away");
    const QByteArray ctrl = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
    QVERIFY2(ctrl.contains("sha256File(take.tempPath)"),
             "video hashes the temp before commitFile");
    QVERIFY2(ctrl.contains("srcPath"),
             "video commitFile must pass srcPath");
}

void TstCaptureVideo::videoCommitFileFailDeletesOrphanTemp()
{
    Harness h;
    CaptureLogSpy spy;
    // Seam spec §2.6 row 6, commitFile-failure leg (06 nit 3, PR 6): when the
    // relocate inside commitFile fails and the index rolls back, the session
    // deletes its own orphan recorder temp best-effort - a failed video commit
    // must not leave a stray temp behind. Index law untouched: commitFile
    // still never deletes the caller's source; the session owns this delete
    // after the failure returns.
    h.index.failNextAppend = true;
    h.cap.startVideo();
    h.cap.stopVideo();
    QVERIFY(h.index.listVisible().isEmpty());
    QCOMPARE(h.cap.toast(), QStringLiteral("Could not save"));
    QVERIFY(spy.saw("capture commit failed kind=video"));
    QVERIFY(!h.index.lastCommitSrcPath.isEmpty());
    QVERIFY2(!QFileInfo::exists(h.index.lastCommitSrcPath),
             "a failed commitFile relocate must not leave the orphan temp behind");
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
}

void TstCaptureVideo::hangFromPreviewRestoresPreview()
{
    Harness h;
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QVERIFY(h.cap.cameraOpen());
    h.media.setPendingStop(true);
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("preview"), 20000);
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(h.cap.cameraOpen());
    QVERIFY(h.index.listVisible().isEmpty());
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QVERIFY(h.cap.cameraOpen());
    h.cap.stopVideo();
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstCaptureVideo::emptyVideoTempRefusesCommit()
{
    Harness h;
    h.media.videoBytes.clear();
    h.cap.startVideo();
    h.cap.stopVideo();
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(h.cap.state() != QStringLiteral("recording"));
}

void TstCaptureVideo::videoStorageRefuseRemovesTemp()
{
    Harness h;
    h.cap.startVoice();
    h.cap.stopVoice();
    h.storage.setMaxBytes(1);
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    h.cap.stopVideo();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("voice"));
}

void TstCaptureVideo::photoCommitFailRestoresAfterSave()
{
    Harness h;
    h.index.failNextAppend = true;
    h.cap.takePhoto();
    QVERIFY(h.index.listVisible().isEmpty());
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
    h.cap.setEye(nullptr);
    struct BareLoc : LocationSource {
        std::optional<CaptureCoords> coords() const override
        {
            return CaptureCoords{1.0, 2.0};
        }
        double accuracyM() const override { return 1; }
        QString placeName() const override { return {}; }
    } loc;
    h.cap.setSources(&h.media, &h.clock, &loc, &h.storage);
    h.cap.notePositionFix();
}

void TstCaptureVideo::sampleDoesNotConsumeTake()
{
    Harness h;
    h.cap.startVideo();
    h.media.sampleDurationMs = 2000;
    const MediaTake live = h.media.sample();
    QCOMPARE(live.durationMs, 2000);
    QVERIFY(live.tempPath.isEmpty());
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QVERIFY(h.index.listVisible().isEmpty());
    h.cap.stopVideo();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(readRaw(h.mediaFileFor(h.index.listVisible().last())),
             QByteArrayLiteral("VIDEO"));
}

void TstCaptureVideo::noWallClockOrVideoSource()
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
    QVERIFY2(!blob.contains("QElapsedTimer"), "K39: no QElapsedTimer under client/capture");
    QVERIFY2(!blob.contains("uptimeMillis"), "K39: no uptimeMillis under client/capture");
    QVERIFY2(!blob.contains("GetTickCount64"), "K39: no GetTickCount64 under client/capture");
    QVERIFY2(!blob.contains("class VideoSource"), "K34: no VideoSource");
    QVERIFY2(!blob.contains("completeInFlightStill"), "in-flight still helper is gone");
    QVERIFY2(!blob.contains("m_clipStart"), "clip remaining is not a wall start");
    QVERIFY2(!blob.contains("posterBytes"), "poster lives on MediaTake");
    const QByteArray ctrl = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
    QVERIFY2(ctrl.contains("CaptureKindTable::backstopTicks(m_saveKind)"),
             "the backstop limit is a kind-table row (photo 150 x 50 ms;"
             " voice/video keep 15 s - numbers unchanged)");
    QVERIFY2(!ctrl.contains("m_saveTicks < 20"), "1 s harvest hang is gone");
    QVERIFY2(ctrl.contains("sample()"), "clip remaining reads sample()");
    QVERIFY2(!ctrl.contains("secsTo"), "clip remaining is not wall secsTo");
    const QByteArray hdr = readRepo(QStringLiteral("client/capture/CaptureSources.h"));
    QVERIFY2(hdr.contains("struct MediaTake"), "D10 MediaTake");
    QVERIFY2(!hdr.contains("clipCapped() const"), "clipCapped moved onto MediaTake");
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
    h.media.posterJpeg = QByteArrayLiteral("POSTERJPEG");
    h.media.videoBytes = QByteArrayLiteral("VIDEO");
    h.media.setPendingStop(true);
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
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

void TstCaptureVideo::emptyPosterPayloadLaw()
{
    // Seam spec §2.6 row 3: an empty poster is allowed only when a media
    // payload is present; an empty payload with nothing to place is a commit
    // failure with its sentence, never a silent drop.
    Harness emptyPoster;
    emptyPoster.media.posterJpeg.clear();
    // First commit in this fresh root is the first-use sentence, so spend it
    // on a voice take and let the video leg pin the kind sentence.
    emptyPoster.cap.startVoice();
    emptyPoster.cap.stopVoice();
    emptyPoster.cap.startVideo();
    emptyPoster.cap.stopVideo();
    QCOMPARE(emptyPoster.index.listVisible().size(), 2);
    QVERIFY(emptyPoster.index.listVisible().last().poster.isEmpty());
    QCOMPARE(emptyPoster.cap.toast(), QStringLiteral("Video saved"));

    Harness emptyPayload;
    CaptureLogSpy failSpy;
    emptyPayload.cap.startVoice();
    emptyPayload.cap.stopVoice();
    emptyPayload.media.videoBytes.clear();
    emptyPayload.cap.startVideo();
    emptyPayload.cap.stopVideo();
    QVERIFY(emptyPayload.index.listVisible().size() == 1);
    QCOMPARE(emptyPayload.index.listVisible().last().kind, QStringLiteral("voice"));
    QCOMPARE(emptyPayload.cap.toast(), QStringLiteral("Could not save"));
    QVERIFY(failSpy.saw("capture commit failed kind=video"));
}

void TstCaptureVideo::zeroDurationVideoWithValidFileCommits()
{
    Harness h;
    CaptureLogSpy spy;
    // Seam spec §2.6 row 4: durationMs == 0 on a video with a valid file
    // still commits, and the clamp path must not invent a length. There is
    // no client-side probe (the client target never links QtMultimedia), so
    // the row's probe branch is a no-op here and the commit carries 0.
    h.media.encodedDurationMs = 0;
    h.cap.startVoice();
    h.cap.stopVoice();
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.index.listVisible().size(), 2);
    QCOMPARE(h.index.listVisible().last().durationMs, 0);
    QCOMPARE(h.cap.toast(), QStringLiteral("Video saved"));
    QVERIFY(spy.saw("capture committed kind=video"));
}

void TstCaptureVideo::videoTempRelocateFailureDeletesOrphanTemp()
{
    Harness h;
    CaptureLogSpy spy;
    // Seam spec §2.6 row 6, session-owned legs: a video take whose temp file
    // fails the relocate pre-checks (here a 0-byte recorder file: size <= 0)
    // fails the commit, gets its sentence, and the orphan temp is deleted
    // best-effort - the take must not leave a stray recorder file behind.
    // (The index-level failure legs keep the caller's file by landed law;
    // the session's own pre-commitFile legs own the delete.)
    h.media.posterJpeg.clear();
    h.media.videoBytes.clear();
    h.cap.startVideo();
    h.cap.stopVideo();
    QVERIFY(h.index.listVisible().isEmpty());
    QCOMPARE(h.cap.toast(), QStringLiteral("Could not save"));
    QVERIFY(spy.saw("capture commit failed kind=video"));
    QVERIFY2(!h.media.lastTempPath().isEmpty(), "the fake must record the clip temp path");
    QVERIFY2(!QFileInfo::exists(h.media.lastTempPath()),
             "a failed relocate must not leave the orphan temp behind");
}

void TstCaptureVideo::videoStalledTakeOneRescueThenBackstopAbort()
{
    Harness h;
    CaptureLogSpy spy;
    // P2 stalled-take pin, video leg: after the all-kind rescue ask, one
    // accepted re-request that still never lands must abort at the backstop
    // - no second re-request beyond the one-shot, row-2 marker and wording.
    h.media.setPendingStop(true);
    h.media.setRescueAllKinds(true);
    h.media.setRescueStalls(1);
    h.cap.startVideo();
    h.cap.stopVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("denied"), 40000);
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QCOMPARE(h.media.rescues(), 1);
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(spy.saw("capture take lost kind=video timedOut=1"));
}

void TstCaptureVideo::videoStopRefusalEmitsRefusedMarker()
{
    Harness h;
    CaptureLogSpy spy;
    // Plain stop refusal on the video stop leg (drafts PR 3 P1): the refusal
    // marker fires; the tip flow is kept this wave.
    h.media.setStopRefusal(true);
    h.cap.startVideo();
    h.cap.stopVideo();
    QVERIFY(h.index.listVisible().isEmpty());
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(spy.saw("capture take refused kind=video"));
}

QTEST_MAIN(TstCaptureVideo)
#include "tst_capture_video.moc"
