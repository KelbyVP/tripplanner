// Brief 15 PR 4. FakeMediaSource photo path: toast, stamp, location, deny, CameraView.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QUrl>

#include "capture/CaptureController.h"
#include "support/FakeCaptureSources.h"
#include "capture/CaptureClock.h"
#include "fake/CaptureLogSpy.h"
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

} // namespace

class TstCapturePhoto : public QObject
{
    Q_OBJECT

private slots:
    void cameraViewExistsAndPinsSource();
    void cmakeNamesCameraViewAndQtMultimedia();
    void noPhotoCaptureLibraryTarget();
    void clientDoesNotCompileQtMediaSource();
    void firstPhotoToastsSavedToYouOnly();
    void laterPhotoToastsPhotoSaved();
    void offsetSourceNeverExif();
    void locationCopiedWhenSetAndAbsentWhenUnset();
    void cameraDenyToastsNeedTheCamera();
    void permissionPromptThenGrantOpensCamera();
    void closeCameraWhileRecordingAbortsAndDismisses();
    void captureStillFailToastsNeedTheCamera();
    void stillAfterOldWindowStillCommits();
    void pendingStillDismissAbortsHarvest();
    void pendingStillFromPreviewDismissCloses();
    void dismissDuringSavingThenRetakePersists();
    void photoHarvestHangAbortsAndToasts();
    void stalledStillRescueReRequestsAndCommits();
    void stalledStillRescueStallsAgainAborts();
    void photoCommitFailureToastsCouldNotSave();
    void photoCommitFailureFromPreviewToastsCouldNotSave();
    void parkRefusalOutcomeThreeNeverSaves();
    void exifSpliceFailureCommitsRawWithMarker();
    void defaultFalseRetryStillAbortsIdentically();
    void startVideoFailFromPreviewStaysPreview();
    void facingDefaultsToRearAndReachesTheSource();
    void stillSavedCarriesTheShotToTheChrome();
    void stillSavedStaysSilentWhenNothingIsSaved();
    void savingIgnoresAFacingChange();
    void verifyUiAllowsClientCmakeMultimedia();
};

void TstCapturePhoto::cameraViewExistsAndPinsSource()
{
    const QString path = QDir(QStringLiteral(TP_REPO_ROOT))
                             .filePath(QStringLiteral("client/qml/capture/CameraView.qml"));
    QVERIFY2(QFileInfo::exists(path), "client/qml/capture/CameraView.qml is missing");
    const QByteArray qml = readRepo(QStringLiteral("client/qml/capture/CameraView.qml"));
    QVERIFY2(!qml.isEmpty(), "CameraView.qml is empty");
    QVERIFY2(qml.contains("import QtMultimedia"), "CameraView must import QtMultimedia");
    QVERIFY2(qml.contains("VideoOutput"), "VideoOutput is paint only");
    QVERIFY2(qml.contains("cameraTopChrome") || qml.contains("topChrome"),
             "Close chrome must sit outside the native VideoOutput");
    QVERIFY2(qml.contains("cameraBottomChrome") || qml.contains("bottomChrome"),
             "Shutter chrome must sit outside the native VideoOutput");
    QVERIFY2(qml.contains("enabled: false") || qml.contains("enabled:false"),
             "VideoOutput must not take input (Android native surface)");
    QVERIFY2(qml.contains("takePhoto()"), "shutter tap calls Capture.takePhoto()");
    QVERIFY2(qml.contains("startVideo()"), "shutter hold calls Capture.startVideo()");
    QVERIFY2(qml.contains("stopVideo()"), "shutter release calls Capture.stopVideo()");
    QVERIFY2(qml.contains("closeCamera()"), "close calls Capture.closeCamera()");
    QVERIFY2(qml.contains("Capture.state === \"saving\""),
             "CameraView must surface the saving state so a pending still is never a silent freeze");
    QVERIFY2(qml.contains("cameraSaving"),
             "CameraView saving indicator must carry objectName cameraSaving");
    QVERIFY2(qml.contains("Capture.toast"),
             "the capture toast sentences are write-only unless CameraView renders them");
    QVERIFY2(qml.contains("cameraToast"),
             "CameraView toast label must carry objectName cameraToast");
    QVERIFY2(qml.contains("cameraFlip"),
             "CameraView must use the Android flip control");
    QVERIFY2(qml.contains("cameraLastStill"),
             "a taken photo must leave a thumbnail on the camera");
    QVERIFY2(qml.contains("onStillSaved"),
             "the shutter must flash when a photo is saved");
    QVERIFY2(!qml.contains("Capture.rearLabel"),
             "the lens control must not invent a Rear label");
    QVERIFY2(!qml.contains("Capture.frontLabel"),
             "the lens control must not invent a Front label");
    QVERIFY2(!qml.contains("Canvas"),
             "the lens flip must be the standard glyph, not a hand-drawn Canvas");
    QVERIFY2(qml.contains("import QtQuick.Shapes") && qml.contains("PathArc"),
             "the flip must draw the Android camera-switch glyph: two arrows circling");
    QVERIFY2(!qml.contains("\"Rear\"") && !qml.contains("\"Front\"")
                 && !qml.contains("\"Back\""),
             "the lens control must not say Rear, Front, or Back - Back is the navigation word");

    const QByteArray frame = readRepo(QStringLiteral("app/qml/AppFrame.qml"));
    QVERIFY2(frame.contains("Capture.cameraOpen"),
             "CameraView Loader must follow cameraOpen so saving does not unmount it");
    QVERIFY2(frame.contains("z: 25"),
             "CameraView Loader must sit above onboarding/update covers");
    QVERIFY2(!frame.contains("Capture.state === \"preview\""),
             "Loader must not key only on preview");
    QVERIFY2(!qml.contains("http://"), "no http:// under qml/capture");
    QVERIFY2(!qml.contains("https://"), "no https:// under qml/capture");
    QVERIFY2(!qml.contains("QNetwork"), "no QNetwork under qml/capture");
    QVERIFY2(!qml.contains("WebSocket"), "no WebSocket under qml/capture");
    QVERIFY2(!qml.contains("PocketBase"), "no PocketBase under qml/capture");
    QVERIFY2(!qml.contains(":8091"), "no :8091 under qml/capture");
    QVERIFY2(!qml.contains("Need the camera"), "no toast literals in QML");
    QVERIFY2(!qml.contains("Photo saved"), "no toast literals in QML");
    QVERIFY2(!qml.contains("Saved to you only."), "no toast literals in QML");
}

void TstCapturePhoto::cmakeNamesCameraViewAndQtMultimedia()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.isEmpty(), "client/CMakeLists.txt is missing");
    QVERIFY2(client.contains("qml/capture/CameraView.qml"),
             "QML_FILES must name qml/capture/CameraView.qml");
    QVERIFY2(client.contains("QtMultimedia"),
             "DEPENDENCIES must name QtMultimedia");
}

void TstCapturePhoto::noPhotoCaptureLibraryTarget()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    const QByteArray tests = readRepo(QStringLiteral("client/tests/CMakeLists.txt"));
    const QByteArray app = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY2(!client.contains("photo-capture"), "K34: no photo-capture target");
    QVERIFY2(!client.contains("voice-capture"), "K34: no voice-capture target");
    QVERIFY2(!tests.contains("photo-capture"), "K34: no photo-capture test target");
    QVERIFY2(!tests.contains("voice-capture"), "K34: no voice-capture test target");
    QVERIFY2(!app.contains("photo-capture"), "K34: no photo-capture app target");
    QVERIFY2(!app.contains("voice-capture"), "K34: no voice-capture app target");
}

void TstCapturePhoto::clientDoesNotCompileQtMediaSource()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.contains("QtMediaSource.cpp"),
             "TripPlannerClient must not compile QtMediaSource.cpp");
}

void TstCapturePhoto::firstPhotoToastsSavedToYouOnly()
{
    CaptureController bare(nullptr);
    bare.setVideoOutput(nullptr);
    Harness h;
    h.cap.setVideoOutput(nullptr);
    h.cap.takePhoto();
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("photo"));
    QCOMPARE(row.mime, QStringLiteral("image/jpeg"));
    QVERIFY(row.path.endsWith(QStringLiteral(".jpg")));
    QCOMPARE(row.source, QStringLiteral("app_capture"));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("PHOTO"));
}

void TstCapturePhoto::laterPhotoToastsPhotoSaved()
{
    Harness h;
    h.cap.takePhoto();
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    h.cap.takePhoto();
    QCOMPARE(h.cap.toast(), QStringLiteral("Photo saved"));
    QCOMPARE(h.index.listVisible().size(), 2);
    QCOMPARE(h.index.listVisible().last().kind, QStringLiteral("photo"));
    QCOMPARE(h.index.listVisible().last().mime, QStringLiteral("image/jpeg"));
}

void TstCapturePhoto::offsetSourceNeverExif()
{
    Harness h;
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().at(0).offsetSource, QStringLiteral("day_field"));
    QVERIFY(h.index.listVisible().at(0).offsetSource != QStringLiteral("exif"));

    DayIdentityRow absent;
    absent.date = QDate(2026, 9, 30);
    absent.segmentTimeOffsetMin = std::nullopt;
    h.cap.setDayStamp(dayStampFrom(&absent));
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().last().offsetSource, QStringLiteral("unknown"));
    QVERIFY(h.index.listVisible().last().offsetSource != QStringLiteral("exif"));

    DayStamp stuffed;
    stuffed.date = QStringLiteral("2026-09-28");
    stuffed.offsetSource = QStringLiteral("exif");
    h.cap.setDayStamp(stuffed);
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().last().offsetSource, QStringLiteral("unknown"));
    QVERIFY(h.index.listVisible().last().offsetSource != QStringLiteral("exif"));
}

void TstCapturePhoto::locationCopiedWhenSetAndAbsentWhenUnset()
{
    Harness h;
    h.location.setCoords(CaptureCoords{44.65, -63.57});
    h.cap.takePhoto();
    QVERIFY(h.index.listVisible().at(0).coords.has_value());
    QCOMPARE(h.index.listVisible().at(0).coords->lat, 44.65);
    QCOMPARE(h.index.listVisible().at(0).coords->lon, -63.57);

    Harness unset;
    unset.cap.takePhoto();
    QVERIFY(!unset.index.listVisible().at(0).coords.has_value());
}

void TstCapturePhoto::cameraDenyToastsNeedTheCamera()
{
    Harness h;
    h.media.setCameraDenied(true);
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("denied"));
    QVERIFY(!h.cap.cameraOpen());
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(h.media.permissionRequests() >= 1);
    QVERIFY(h.index.listVisible().isEmpty());
    h.cap.takePhoto();
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCapturePhoto::permissionPromptThenGrantOpensCamera()
{
    Harness h;
    h.media.setCameraDenied(true);
    h.media.setGrantOnRequest(true);
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QVERIFY(h.cap.cameraOpen());
    QVERIFY(h.media.permissionRequests() >= 1);
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("photo"));
}

void TstCapturePhoto::closeCameraWhileRecordingAbortsAndDismisses()
{
    Harness h;
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    h.cap.startVideo();
    QCOMPARE(h.cap.state(), QStringLiteral("recording"));
    QVERIFY(h.cap.cameraOpen());
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
    QVERIFY(!h.cap.cameraOpen());
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCapturePhoto::captureStillFailToastsNeedTheCamera()
{
    Harness h;
    h.media.setCaptureStillFails(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("denied"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCapturePhoto::pendingStillDismissAbortsHarvest()
{
    Harness h;
    h.media.setPendingStop(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QVERIFY(h.index.listVisible().isEmpty());
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
    QVERIFY(!h.cap.cameraOpen());
    QVERIFY(!h.media.pendingStop());
    QCOMPARE(h.cap.toast(), QStringLiteral("Capture discarded"));
    QTest::qWait(150);
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCapturePhoto::pendingStillFromPreviewDismissCloses()
{
    Harness h;
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QVERIFY(h.cap.cameraOpen());
    h.media.setPendingStop(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QVERIFY(h.cap.cameraOpen());
    QVERIFY(h.index.listVisible().isEmpty());
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
    QVERIFY(!h.cap.cameraOpen());
    QVERIFY(!h.media.pendingStop());
    QCOMPARE(h.cap.toast(), QStringLiteral("Capture discarded"));
    QTest::qWait(150);
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstCapturePhoto::dismissDuringSavingThenRetakePersists()
{
    Harness h;
    h.media.setPendingStop(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    h.cap.closeCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
    QVERIFY(h.index.listVisible().isEmpty());
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    h.media.setPendingStop(false);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("photo"));
    QCOMPARE(row.mime, QStringLiteral("image/jpeg"));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("PHOTO"));
}

void TstCapturePhoto::stillAfterOldWindowStillCommits()
{
    Harness h;
    h.media.setPendingStop(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    // A real device can land the first still past the old 3 s backstop
    // (first still after preview, thermal throttle, loaded UI thread). A
    // still that arrives inside the window commits - it is not discarded
    // and the camera is not reported broken.
    QTest::qWait(3400);
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    h.media.setPendingStop(false);
    QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("idle"), 4000);
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(h.index.listVisible().at(0).kind, QStringLiteral("photo"));
    QCOMPARE(readRaw(h.mediaFileFor(h.index.listVisible().at(0))),
             QByteArrayLiteral("PHOTO"));
}

void TstCapturePhoto::photoHarvestHangAbortsAndToasts()
{
    QElapsedTimer timer;
    timer.start();
    Harness h;
    h.media.setPendingStop(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("denied"), 20000);
    // The backstop is not the permission-refusal sentence: the camera here is
    // open and working, the stall ate the take.
    QCOMPARE(h.cap.toast(), QStringLiteral("Camera stalled"));
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(!h.media.pendingStop());
    QVERIFY2(timer.elapsed() < 15000,
             "a hung still harvest must recover inside the 7.5 s backstop,"
             " not freeze for 15");
}

void TstCapturePhoto::stalledStillRescueReRequestsAndCommits()
{
    Harness h;
    h.media.setPendingStop(true);
    h.media.setRescueDelivers(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    // The device stalls the first still request: no imageCaptured, no
    // errorOccurred. The backstop must re-request the take once on the still
    // active camera instead of discarding it at 7.5 s - the photo the binding
    // repro lost is this one.
    QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("idle"), 15000);
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QCOMPARE(h.media.rescues(), 1);
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("photo"));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("PHOTO"));
}

void TstCapturePhoto::stalledStillRescueStallsAgainAborts()
{
    QElapsedTimer timer;
    timer.start();
    Harness h;
    h.media.setPendingStop(true);
    // The rescue is one-shot: the re-request is accepted, but the take still
    // never lands, so the second window aborts as the old backstop did.
    h.media.setRescueStalls(1);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("denied"), 25000);
    QCOMPARE(h.cap.toast(), QStringLiteral("Camera stalled"));
    QCOMPARE(h.media.rescues(), 1);
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(!h.media.pendingStop());
    QVERIFY2(timer.elapsed() < 24000,
             "stall + failed rescue must recover inside the second 7.5 s window,"
             " not hang past 24 s");
}

void TstCapturePhoto::photoCommitFailureToastsCouldNotSave()
{
    Harness h;
    h.index.failNextAppend = true;
    h.cap.takePhoto();
    // A silent return to preview read as "Saving..." then nothing: the binding
    // repro's empty Memories with no sentence anywhere. The failure must be
    // distinguishable from success and from a stall.
    QVERIFY(h.index.listVisible().isEmpty());
    QCOMPARE(h.cap.state(), QStringLiteral("idle"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Could not save"));
}

void TstCapturePhoto::photoCommitFailureFromPreviewToastsCouldNotSave()
{
    Harness h;
    h.cap.openCamera();
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    h.index.failNextAppend = true;
    h.cap.takePhoto();
    QVERIFY(h.index.listVisible().isEmpty());
    QCOMPARE(h.cap.state(), QStringLiteral("preview"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Could not save"));
    QVERIFY(h.cap.cameraOpen());
}

void TstCapturePhoto::facingDefaultsToRearAndReachesTheSource()
{
    Harness h;
    QCOMPARE(h.cap.facing(), QStringLiteral("rear"));
    h.cap.openCamera();
    h.cap.setFacing(QStringLiteral("front"));
    QCOMPARE(h.cap.facing(), QStringLiteral("front"));
    QCOMPARE(h.media.facingSeen, QStringLiteral("front"));
    h.cap.setFacing(QStringLiteral("side"));
    QCOMPARE(h.cap.facing(), QStringLiteral("front"));
    QCOMPARE(h.media.facingSeen, QStringLiteral("front"));
}

void TstCapturePhoto::stillSavedCarriesTheShotToTheChrome()
{
    // "After the shutter, something visible must happen": the thumbnail on
    // the camera chrome is that shot's file, not a stale or made-up url.
    Harness h;
    QSignalSpy saved(&h.cap, &CaptureController::stillSaved);
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(h.cap.lastStillUrl(), QUrl::fromLocalFile(h.mediaFileFor(row)).toString());
    QCOMPARE(saved.count(), 1);
    QVERIFY2(QFileInfo::exists(QUrl(h.cap.lastStillUrl()).toLocalFile()),
             "the last-still thumbnail must point at the file that just committed");

    // The next shutter replaces it: the chrome shows the latest shot.
    h.cap.takePhoto();
    const CaptureRecord newer = h.index.listVisible().last();
    QCOMPARE(h.cap.lastStillUrl(), QUrl::fromLocalFile(h.mediaFileFor(newer)).toString());
    QCOMPARE(saved.count(), 2);
}

void TstCapturePhoto::stillSavedStaysSilentWhenNothingIsSaved()
{
    Harness h;
    QSignalSpy saved(&h.cap, &CaptureController::stillSaved);
    h.media.setCaptureStillFails(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("denied"));
    QVERIFY(h.index.listVisible().isEmpty());
    QCOMPARE(saved.count(), 0);
    QVERIFY(h.cap.lastStillUrl().isEmpty());
}

void TstCapturePhoto::savingIgnoresAFacingChange()
{
    Harness h;
    h.cap.openCamera();
    h.media.setPendingStop(true);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    h.cap.setFacing(QStringLiteral("front"));
    QCOMPARE(h.cap.facing(), QStringLiteral("rear"));
    QCOMPARE(h.media.facingSeen, QStringLiteral("rear"));
}

void TstCapturePhoto::parkRefusalOutcomeThreeNeverSaves()
{
    Harness h;
    CaptureLogSpy spy;
    h.media.setCaptureStillFails(true);
    h.cap.takePhoto();
    // Parking outcome 3 (plain refusal, seam spec §2.1 / §2.6 row 1): the
    // take never enters saving - tip kDenied state, the refusal sentence,
    // and the refusal log marker, never a silent drop.
    QCOMPARE(h.cap.state(), QStringLiteral("denied"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Need the camera"));
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(spy.saw("capture take refused kind=photo"));
}

void TstCapturePhoto::exifSpliceFailureCommitsRawWithMarker()
{
    Harness h;
    CaptureLogSpy spy;
    h.media.setUnsplicableExif(true);
    h.cap.takePhoto();
    // Seam spec §2.6 row 5 (drafts PR 3): the take is never dropped over a
    // failed EXIF splice - the raw JPEG commits exactly as the success path,
    // with the audible marker and a success sentence, never silence.
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.kind, QStringLiteral("photo"));
    QCOMPARE(readRaw(h.mediaFileFor(row)), QByteArrayLiteral("PHOTO"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Saved to you only."));
    QVERIFY(spy.saw("capture exif splice failed; committing raw"));
    QVERIFY(spy.saw("capture committed kind=photo"));
}

void TstCapturePhoto::defaultFalseRetryStillAbortsIdentically()
{
    struct ParkedSource : MediaSource {
        bool permitted(MediaKind) const override { return true; }
        bool start(MediaKind) override { return true; }
        bool stop(MediaTake *) override { return false; }
        bool captureStill(MediaTake *) override { return false; }
        double level() const override { return 0; }
        bool pendingStop() const override { return true; }
        bool takePending(MediaTake *) override { return false; }
    } parked;
    QElapsedTimer timer;
    timer.start();
    Harness h;
    CaptureLogSpy spy;
    h.cap.setSources(&parked, &h.clock, &h.location, &h.storage);
    h.cap.takePhoto();
    QCOMPARE(h.cap.state(), QStringLiteral("saving"));
    // Seam spec §4.2: a source with no rescue capability (the interface
    // default answers false) aborts identically at the photo backstop - the
    // session asks once, the default says no, the take is discarded with the
    // stall sentence. A parked take is outcome 2, never a refusal.
    QTRY_COMPARE_WITH_TIMEOUT(h.cap.state(), QStringLiteral("denied"), 20000);
    QCOMPARE(h.cap.toast(), QStringLiteral("Camera stalled"));
    QVERIFY(h.index.listVisible().isEmpty());
    QVERIFY(!spy.saw("capture take refused"));
    QVERIFY2(timer.elapsed() < 12000,
             "a default-false rescue must abort inside the first 7.5 s"
             " window, not burn a second one");
}

void TstCapturePhoto::startVideoFailFromPreviewStaysPreview()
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

void TstCapturePhoto::verifyUiAllowsClientCmakeMultimedia()
{
    const QByteArray text = readRepo(QStringLiteral("tools/verify-ui.ps1"));
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY2(text.contains("-ieq \"client/CMakeLists.txt\""),
             "multimedia-scope allow must name client/CMakeLists.txt exactly");
}

QTEST_MAIN(TstCapturePhoto)
#include "tst_capture_photo.moc"
