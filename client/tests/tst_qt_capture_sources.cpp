// Brief 15 PR 3. QtMediaSource offscreen probe and structural pins (K20, K27).
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QTemporaryDir>

#include "capture-qt/QtMediaSource.h"
#include "capture-qt/QtScreenMedia.h"
#include "support/RepoBytes.h"

namespace {

using tptest::readRepo;

QString mediaPath()
{
    return QDir(QStringLiteral(TP_REPO_ROOT))
        .filePath(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
}

} // namespace

class TstQtCaptureSources : public QObject
{
    Q_OBJECT

private slots:
    void probeIsFalseOffscreen();
    void startVoiceOffscreenIsFalse();
    void photoOffscreenIsFalse();
    void videoOffscreenIsFalse();
    void videoSourcePinsEncodeAndFailClosed();
    void videoStillDoesNotStealRecorderPayload();
    void verifyUiExemptsExactMediaSourceFile();
    void exemptionIsNotAWildcard();
    void doesNotFinalizeOnApplicationState();
    void sourceLivesUnderClientCaptureWithoutNetwork();
    void hardwarePinsDoNotFakeLevelOrPumpEvents();
    void photoSourcePinsJpegOrientationNoClockExif();
    void stillRescueReRequestsOnTheLiveCamera();
    void photoStillUsesViewfinderNotImageCapture();
    void videoStartDoesNotCaptureAStill();
    void videoRecordLeavesTheLiveCameraUp();
    void viewfinderRotationBecomesPixels();
    void facingSelectsFrontOrRearCamera();
    void videoHarvestLeavesTempAndDoesNotReadAll();
    void abortRemovesActualLocationAndKeepsPreviewCamera();
    void screenMediaReadsAFileAndDecodesNoFrameFromOne();
    void screenMediaAsksNothingWhenNoTimeIsNamed();
    void screenMediaSourcePinsTheSinkAndTheFailClosedShape();
    void screenMediaIsOnTheAppTargetAndNotOnTheClientLibrary();
};

void TstQtCaptureSources::probeIsFalseOffscreen()
{
    QCOMPARE(QGuiApplication::platformName(), QStringLiteral("offscreen"));
    QtMediaSource src;
    QCOMPARE(src.probe(), false);
}

void TstQtCaptureSources::startVoiceOffscreenIsFalse()
{
    QtMediaSource src;
    QCOMPARE(src.start(MediaKind::Voice), false);
    MediaTake take;
    QCOMPARE(src.stop(&take), false);
    QCOMPARE(src.captureStill(&take), false);
    QCOMPARE(src.sample().clipCapped, false);
    src.abort();
    QCOMPARE(src.sample().durationMs, 0);
}

void TstQtCaptureSources::photoOffscreenIsFalse()
{
    QCOMPARE(QGuiApplication::platformName(), QStringLiteral("offscreen"));
    QtMediaSource src;
    QCOMPARE(src.probe(), false);
    QCOMPARE(src.permitted(MediaKind::Photo), false);
    QCOMPARE(src.start(MediaKind::Photo), false);
    MediaTake take;
    QCOMPARE(src.captureStill(&take), false);
}

void TstQtCaptureSources::videoOffscreenIsFalse()
{
    QCOMPARE(QGuiApplication::platformName(), QStringLiteral("offscreen"));
    QtMediaSource src;
    QCOMPARE(src.probe(), false);
    QCOMPARE(src.permitted(MediaKind::Video), false);
    QCOMPARE(src.start(MediaKind::Video), false);
    MediaTake take;
    QCOMPARE(src.stop(&take), false);
}

void TstQtCaptureSources::videoSourcePinsEncodeAndFailClosed()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(cpp.contains("1920"), "default request is 1920 wide");
    QVERIFY2(cpp.contains("1080"), "default request is 1080 high");
    QVERIFY2(cpp.contains("60"), "default request is 60 fps");
    QVERIFY2(cpp.contains("QMediaFormat::VideoCodec::MPEG4"),
             "Android records MPEG-4 part 2, the encoder this FFmpeg build can finish");
    QVERIFY2(cpp.contains("H265"),
             "other platforms still request HEVC when the format supports it");
    QVERIFY2(cpp.contains("H264"),
             "other platforms fall back to H.264");
    QVERIFY2(cpp.contains("AAC"), "audio codec is AAC");
    QVERIFY2(cpp.contains("180"), "180 s clip cap");
    QVERIFY2(cpp.contains("mode_effective"),
             "1080p60 fallback logs mode_effective");
    QVERIFY2(!cpp.contains("3840"), "must not request 4K");
    QVERIFY2(!cpp.contains("2160"), "must not request 4K");
    QVERIFY2(!cpp.contains("QEventLoop"), "QEventLoop is a verify-ui FAIL");
    QVERIFY2(!cpp.contains("processEvents"), "stop must not pump events");
    QVERIFY2(!cpp.contains("OffsetTimeOriginal"),
             "must not write OffsetTimeOriginal");
    const int probeAt = cpp.indexOf("bool QtMediaSource::probe()");
    const int probeNext = cpp.indexOf("\nbool QtMediaSource::", probeAt + 8);
    QVERIFY2(probeAt >= 0 && probeNext > probeAt, "probe() is missing");
    QVERIFY2(!cpp.mid(probeAt, probeNext - probeAt).contains("videoInputs"),
             "probe must not key on videoInputs()");
}

void TstQtCaptureSources::videoStillDoesNotStealRecorderPayload()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(!cpp.contains("MediaKind::Video && !pendingStop"),
             "finishStill must fill poster for Video even when pendingStop");
    const QString text = QString::fromUtf8(cpp);
    QRegularExpression photoRecapture(
        QStringLiteral("activeChanged[\\s\\S]{0,400}kind == MediaKind::Photo"
                       "[\\s\\S]{0,160}capture\\("));
    QVERIFY2(photoRecapture.match(text).hasMatch(),
             "activeChanged recapture must be Photo only");
    QRegularExpression imageErr(
        QStringLiteral("QImageCapture::errorOccurred[\\s\\S]{0,500}"
                       "kind == MediaKind::Video"));
    QVERIFY2(imageErr.match(text).hasMatch(),
             "imageCapture errors must not harvestStill for Video");
    QRegularExpression cameraErr(
        QStringLiteral("QCamera::errorOccurred[\\s\\S]{0,500}"
                       "kind == MediaKind::Video"));
    QVERIFY2(cameraErr.match(text).hasMatch(),
             "camera errors must not harvestStill for Video");
    // Phone hotfix 0.6.15: empty harvestStill({}) on photo error was the
    // "Need the camera" ~3 s empty-take path (skipped retryStill).
    QVERIFY2(!cpp.contains("harvestStill({})"),
             "photo still errors must not finish an empty take");
    QVERIFY2(cpp.contains("requestStillRescue()"),
             "photo still errors/empty encode must re-request via requestStillRescue");
    const QByteArray jpeg = readRepo(QStringLiteral("client/capture-qt/JpegExif.cpp"));
    QVERIFY2(jpeg.contains("convertToFormat(QImage::Format_RGB32)"),
             "JPEG encode must convert Android YUV/RGBA frames to RGB32");
    QVERIFY2(jpeg.contains("setQuality(92)"),
             "stills are JPEG quality 92");
    QVERIFY2(jpeg.contains("0x0112"),
             "the writer stamps EXIF Orientation");
}

void TstQtCaptureSources::verifyUiExemptsExactMediaSourceFile()
{
    QVERIFY2(QFileInfo(mediaPath()).isFile(),
             "QtMediaSource.cpp is missing; exemption is untestable");
    const QByteArray text = readRepo(QStringLiteral("tools/verify-ui.ps1"));
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY2(text.contains("QtMediaSource.cpp"),
             "verify-ui.ps1 does not name QtMediaSource.cpp");
    QVERIFY2(text.contains("-ieq \"QtMediaSource.cpp\"")
                 || text.contains("-eq \"QtMediaSource.cpp\""),
             "exemption is not an exact file name compare");

    // Brief 19 PR 6. The clip decoder is exempt on the same grounds and by the
    // same shape: an exact file name, twice - once so the file is not reported
    // as never loaded, and once so its lines are not measured.
    QVERIFY2(QFileInfo(QDir(QStringLiteral(TP_REPO_ROOT))
                           .filePath(QStringLiteral("client/capture-qt/QtScreenMedia.cpp")))
                 .isFile(),
             "QtScreenMedia.cpp is missing; exemption is untestable");
    QVERIFY2(text.contains("-ieq \"QtScreenMedia.cpp\""),
             "the clip decoder exemption is not an exact file name compare");
    // Named twice on purpose: once in --excluded_sources so its lines are not
    // measured, once in the never-loaded sweep so it is not reported missing.
    QVERIFY2(text.count(QByteArrayLiteral("QtScreenMedia.cpp")) >= 2,
             "the clip decoder is not excluded from the coverage measurement");
}

void TstQtCaptureSources::exemptionIsNotAWildcard()
{
    const QByteArray text = readRepo(QStringLiteral("tools/verify-ui.ps1"));
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY2(!text.contains("QtMedia*.cpp"), "exemption uses a QtMedia* wildcard");
    QVERIFY2(!text.contains("*MediaSource*"), "exemption uses a *MediaSource* wildcard");
    QVERIFY2(!text.contains("QtScreen*.cpp"), "exemption uses a QtScreen* wildcard");
    QVERIFY2(!text.contains("*ScreenMedia*"), "exemption uses a *ScreenMedia* wildcard");
}

void TstQtCaptureSources::doesNotFinalizeOnApplicationState()
{
    QtMediaSource src;
    src.applicationStateChanged();
    QCOMPARE(src.probe(), false);

    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(!cpp.contains("ApplicationInactive"),
             "QtMediaSource must not stop on ApplicationInactive");
    QVERIFY2(!cpp.contains("ApplicationHidden"),
             "QtMediaSource must not stop on ApplicationHidden");
    QVERIFY2(!cpp.contains("ApplicationSuspended"),
             "QtMediaSource must not stop on ApplicationSuspended");
}

void TstQtCaptureSources::sourceLivesUnderClientCaptureWithoutNetwork()
{
    const QFileInfo info(mediaPath());
    QVERIFY(info.isFile());
    QCOMPARE(info.fileName(), QStringLiteral("QtMediaSource.cpp"));
    const QString abs = QDir::fromNativeSeparators(info.absoluteFilePath());
    QVERIFY2(abs.contains(QStringLiteral("/client/capture-qt/")),
             "QtMediaSource.cpp must live under client/capture-qt/");

    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    const QByteArray hdr = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.h"));
    QVERIFY(!cpp.contains("QNetwork"));
    QVERIFY(!cpp.contains("http://"));
    QVERIFY(!cpp.contains("https://"));
    QVERIFY(!cpp.contains("PocketBase"));
    QVERIFY(!cpp.contains(":8091"));
    QVERIFY(!hdr.contains("QNetwork"));
    QVERIFY(!hdr.contains("http://"));
    QVERIFY(!hdr.contains("https://"));
    QVERIFY(!hdr.contains("PocketBase"));
    QVERIFY(!hdr.contains(":8091"));
    QVERIFY(!hdr.contains("QMediaRecorder"));
    QVERIFY(!hdr.contains("QAudioInput"));
    QVERIFY(!hdr.contains("QCamera"));
    QVERIFY(!hdr.contains("QImageCapture"));
}

void TstQtCaptureSources::hardwarePinsDoNotFakeLevelOrPumpEvents()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(!cpp.contains("processEvents"), "stop must not pump the GUI loop");
    QVERIFY2(!cpp.contains("QEventLoop"), "QEventLoop is a verify-ui FAIL");
    QVERIFY2(!cpp.contains("level = 0.5") && !cpp.contains("level=0.5"),
             "level must not be a constant 0.5");
    QVERIFY2(!cpp.contains("audioInputs"),
             "probe must not key on audioInputs()");
    QVERIFY2(cpp.contains("errorOccurred"), "must connect errorOccurred");
    QVERIFY2(cpp.contains("QAudioSource"), "level tap is QAudioSource");
    QVERIFY2(cpp.contains("isAvailable()"),
             "start must fail closed when the recorder is unavailable");
    QVERIFY2(cpp.contains("device().isNull()"),
             "permitted must fail on an empty default device");
    QVERIFY2(cpp.contains("requestPermission"),
             "capture path must raise OS consent, not toast-only");
    QVERIFY2(cpp.contains("android.permission.CAMERA"),
             "CAMERA must be requested on Android");
    QVERIFY2(cpp.contains("android.permission.RECORD_AUDIO"),
             "RECORD_AUDIO must be requested on Android");
    QVERIFY2(cpp.contains("abortStart"),
             "start failure after open must delete the temp file");
    QVERIFY2(cpp.contains("RecordingState"),
             "start must require RecordingState");
    QRegularExpression orSuccess(
        QStringLiteral("error\\(\\)\\s*!=\\s*QMediaRecorder::NoError[\\s\\S]{0,120}"
                       "recorderState\\(\\)\\s*!=\\s*QMediaRecorder::RecordingState"));
    QVERIFY2(!orSuccess.match(QString::fromUtf8(cpp)).hasMatch(),
             "start success must not be NoError || RecordingState");
}

void TstQtCaptureSources::photoSourcePinsJpegOrientationNoClockExif()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    const QByteArray hdr = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.h"));
    const QByteArray jpeg = readRepo(QStringLiteral("client/capture-qt/JpegExif.cpp"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(jpeg.contains("setQuality(92)"), "JPEG quality must be 92");
    QVERIFY2(jpeg.contains("0x0112"), "must write EXIF Orientation tag 0x0112");
    QVERIFY2(jpeg.contains("0xE1"), "must write JPEG APP1 marker");
    QVERIFY2(!cpp.contains("OffsetTimeOriginal"),
             "must not write OffsetTimeOriginal");
    QVERIFY2(!cpp.contains("processEvents"), "captureStill must not pump events");
    QVERIFY2(!cpp.contains("QEventLoop"), "QEventLoop is a verify-ui FAIL");
    const int probeAt = cpp.indexOf("bool QtMediaSource::probe()");
    const int probeNext = cpp.indexOf("\nbool QtMediaSource::", probeAt + 8);
    QVERIFY2(probeAt >= 0 && probeNext > probeAt, "probe() is missing");
    QVERIFY2(!cpp.mid(probeAt, probeNext - probeAt).contains("videoInputs"),
             "probe must not key on videoInputs()");
    QVERIFY2(!hdr.contains("QCamera"), "header must not name QCamera");
    QVERIFY2(!hdr.contains("QImageCapture"), "header must not name QImageCapture");
    QVERIFY2(!hdr.contains("QMediaRecorder"), "header must not name QMediaRecorder");
    QVERIFY2(!hdr.contains("QAudioInput"), "header must not name QAudioInput");
}

void TstQtCaptureSources::photoStillUsesViewfinderNotImageCapture()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    const int at = cpp.indexOf("bool QtMediaSource::captureStill(");
    QVERIFY2(at >= 0, "captureStill is missing");
    const int next = cpp.indexOf("\nbool QtMediaSource::", at + 10);
    QVERIFY(next > at);
    const QByteArray body = cpp.mid(at, next - at);
    QVERIFY2(body.contains("videoSink()"),
             "a photo must come from the live viewfinder sink");
    QVERIFY2(body.contains("toImage()"),
             "the viewfinder frame must become an image before JPEG encode");
    QVERIFY2(body.contains("frame.rotation()"),
             "a landscape hold must be baked into the pixels");
    QVERIFY2(body.contains("uprightViewfinderFrame"),
             "captureStill must turn the frame upright before encode");
    QVERIFY2(body.contains("uprightDegreesForHold"),
             "a landscape hold must add the display rotation");
    QVERIFY2(!body.contains("imageCapture->capture()"),
             "QImageCapture::capture disconnects the Android camera and "
             "finalizeStillPhoto NPEs on a null CameraDevice");
}

void TstQtCaptureSources::videoStartDoesNotCaptureAStill()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    const int at = cpp.indexOf("bool QtMediaSource::startVideo()");
    QVERIFY2(at >= 0, "startVideo is missing");
    const int next = cpp.indexOf("\nbool QtMediaSource::", at + 10);
    QVERIFY(next > at);
    const QByteArray body = cpp.mid(at, next - at);
    QVERIFY2(!body.contains("imageCapture->capture()"),
             "starting a clip must not run the still capture that disconnects this phone");
    QVERIFY2(!body.contains("toImage"),
             "the record-start path must not grab a viewfinder frame; "
             "the poster waits for the stop");
    QVERIFY2(!body.contains("setCameraFormat"),
             "a format change on an active camera restarts it and empties "
             "the clip; the device format belongs to the fresh open, "
             "before the camera starts");
    QVERIFY2(!body.contains("videoSink()"),
             "no viewfinder grab on the record-start path");
    QVERIFY2(!body.contains("encodeJpeg92"),
             "no poster encode on the record-start path");
    QVERIFY2(!body.contains("uprightViewfinderFrame"),
             "no viewfinder turnaround on the record-start path");
    QVERIFY2(!body.contains("setupPhoto"),
             "video opens a video-only camera session; QImageCapture is "
             "not attached to the video session");
}

void TstQtCaptureSources::videoRecordLeavesTheLiveCameraUp()
{
    const QByteArray session = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
    const int openAt = session.indexOf("void CaptureSession::openCamera()");
    const int openNext = session.indexOf("\nvoid CaptureSession::", openAt + 10);
    QVERIFY2(openAt >= 0 && openNext > openAt, "openCamera is missing");
    const QByteArray openBody = session.mid(openAt, openNext - openAt);
    QVERIFY2(openBody.contains("m_mode == QLatin1String(\"video\")"),
             "Take video must not open the photo session");
    QVERIFY2(openBody.contains("preview(MediaKind::Video)"),
             "a video preview has no QImageCapture attached");

    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    const int at = cpp.indexOf("bool QtMediaSource::startVideo()");
    const int next = cpp.indexOf("\nbool QtMediaSource::", at + 10);
    QVERIFY2(at >= 0 && next > at, "startVideo is missing");
    const QByteArray body = cpp.mid(at, next - at);
    const int keep = body.indexOf("} else {");
    const int record = body.indexOf("recorder->record()", keep);
    QVERIFY2(keep >= 0 && record > keep, "the already-previewing record path is missing");
    const QByteArray keepBody = body.mid(keep, record - keep);
    QVERIFY2(!keepBody.contains("setVideoResolution"),
             "setVideoResolution on the live Pixel camera destroys QtCamera2");
    QVERIFY2(!keepBody.contains("setVideoFrameRate"),
             "setVideoFrameRate on the live Pixel camera destroys QtCamera2");
    QVERIFY2(!keepBody.contains("setMediaFormat"),
             "setMediaFormat on the live Pixel camera destroys QtCamera2");
    QVERIFY2(!keepBody.contains("setImageCapture"),
             "detaching QImageCapture on the live camera restarts the session");
    QVERIFY2(!keepBody.contains("setupVideoRecorder"),
             "attaching the recorder on the live Pixel camera destroyed QtCamera2");
    QVERIFY2(!keepBody.contains("dropRecorder"),
             "the live record path must not detach and reattach the recorder");

    const int previewAt = cpp.indexOf("bool QtMediaSource::preview(");
    const int previewNext = cpp.indexOf("\nbool QtMediaSource::", previewAt + 10);
    QVERIFY2(previewAt >= 0 && previewNext > previewAt, "preview is missing");
    const QByteArray previewBody = cpp.mid(previewAt, previewNext - previewAt);
    const int setupRec = previewBody.indexOf("setupVideoRecorder");
    const int camStart = previewBody.indexOf("camera->start()");
    QVERIFY2(setupRec >= 0 && camStart > setupRec,
             "the recorder is attached before the camera starts");
    QVERIFY2(previewBody.contains("setupVideoCamera"),
             "video preview uses the video camera, not the still camera");
    QVERIFY2(!previewBody.contains("setupPhoto"),
             "video preview must not attach QImageCapture");
    QVERIFY2(!previewBody.contains("record()"),
             "opening the viewfinder must not start the encoder");

    const int permAt = cpp.indexOf("bool QtMediaSource::permitted(");
    const int permNext = cpp.indexOf("\nbool QtMediaSource::", permAt + 10);
    QVERIFY2(permAt >= 0 && permNext > permAt, "permitted is missing");
    const QByteArray permBody = cpp.mid(permAt, permNext - permAt);
    QVERIFY2(!permBody.contains("QCamera camera"),
             "a temporary QCamera while the preview is open destroys QtCamera2");
    QVERIFY2(permBody.contains("defaultVideoInput()"),
             "permission still checks that a camera device exists");

    // Pixel log: c2.google.hevc.encoder opened, queued no frame, and
    // avcodec_send_frame(NULL) never returned, so StoppedState never arrived.
    QVERIFY2(cpp.contains("QT_FFMPEG_ENCODING_HW_DEVICE_TYPES"),
             "MediaCodec HEVC must be off before the recorder is created");
    const int soft = previewBody.indexOf("useSoftwareVideoEncoder()");
    QVERIFY2(soft >= 0 && setupRec > soft,
             "the software encoder is selected before the recorder attaches");

    // Android libavcodec has hevc_mediacodec and h264_mediacodec only.
    // c2.google.hevc.encoder opened, queued no frame, and the flush never
    // returned. The native encoder in that library is MPEG-4 part 2.
    const int applyAt = cpp.indexOf("void applyRecordedVideoFormat(");
    const int applyNext = cpp.indexOf("\nQCameraDevice ", applyAt + 10);
    QVERIFY2(applyAt >= 0 && applyNext > applyAt, "applyRecordedVideoFormat is missing");
    const QByteArray applyBody = cpp.mid(applyAt, applyNext - applyAt);
    QVERIFY2(applyBody.contains("Q_OS_ANDROID")
                 && applyBody.contains("QMediaFormat::VideoCodec::MPEG4"),
             "Android must record MPEG-4 part 2; this FFmpeg has no software H.264 or HEVC encoder");
    QVERIFY2(previewBody.contains("applyRecordedVideoFormat("),
             "preview selects the codec before the camera starts");
    QVERIFY2(body.contains("applyRecordedVideoFormat("),
             "a cold video start uses the same codec");
    QVERIFY2(!keepBody.contains("applyRecordedVideoFormat("),
             "the live record path must not change the format already set on the open camera");
}

void TstQtCaptureSources::viewfinderRotationBecomesPixels()
{
    QImage src(2, 1, QImage::Format_RGB32);
    src.setPixel(0, 0, qRgb(255, 0, 0));
    src.setPixel(1, 0, qRgb(0, 0, 255));
    const QImage same = uprightViewfinderFrame(src, QtVideo::Rotation::None);
    QCOMPARE(same.size(), src.size());
    QCOMPARE(same.pixel(0, 0), qRgb(255, 0, 0));
    const QImage flip = uprightViewfinderFrame(src, QtVideo::Rotation::Clockwise180);
    QCOMPARE(flip.size(), QSize(2, 1));
    QCOMPARE(flip.pixel(0, 0), qRgb(0, 0, 255));
    QCOMPARE(flip.pixel(1, 0), qRgb(255, 0, 0));
    const QImage side = uprightViewfinderFrame(src, QtVideo::Rotation::Clockwise90);
    QCOMPARE(side.size(), QSize(1, 2));
    QCOMPARE(uprightDegreesForHold(0), 0);
    QCOMPARE(uprightDegreesForHold(90), 270);
    QCOMPARE(uprightDegreesForHold(180), 180);
    QCOMPARE(uprightDegreesForHold(270), 90);
}

void TstQtCaptureSources::facingSelectsFrontOrRearCamera()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    QVERIFY2(cpp.contains("QCameraDevice::FrontFace"),
             "front selects the front-facing camera");
    QVERIFY2(cpp.contains("QCameraDevice::BackFace"),
             "rear selects the back-facing camera");
    QVERIFY2(cpp.contains("setCameraDevice"),
             "a live preview switches lenses with setCameraDevice");
    QVERIFY2(cpp.contains("videoInputs"),
             "the lens list is QMediaDevices::videoInputs");
    const int at = cpp.indexOf("void QtMediaSource::setFacing(");
    const int next = cpp.indexOf("\nMediaTake QtMediaSource::", at + 8);
    QVERIFY2(at >= 0 && next > at, "setFacing is missing");
    const QByteArray body = cpp.mid(at, next - at);
    QVERIFY2(body.contains("setCameraDevice"),
             "a live preview switches lenses with setCameraDevice");
    QVERIFY2(!body.contains("imageCapture->capture()"),
             "switching lenses must not start the still-capture crash path");
}

void TstQtCaptureSources::stillRescueReRequestsOnTheLiveCamera()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(cpp.contains("bool QtMediaSource::retryStill()"),
             "the stall rescue seam is QtMediaSource::retryStill");
    const int at = cpp.indexOf("bool QtMediaSource::retryStill()");
    const int next = cpp.indexOf("\nbool QtMediaSource::", at + 10);
    const int end = next > 0 ? next : cpp.indexOf("\ndouble QtMediaSource::", at + 10);
    QVERIFY(end > at);
    const QByteArray body = cpp.mid(at, end - at);
    QVERIFY2(body.contains("imageCapture->capture()"),
             "the rescue re-requests the still on the live camera");
    QVERIFY2(body.contains("pendingStop") && body.contains("harvested"),
             "the rescue only runs while a take is parked and nothing harvested");
    QVERIFY2(!body.contains("abort()"),
             "the rescue must keep the parked take alive, not discard it");
    QVERIFY2(!body.contains("harvestStill"),
             "the rescue must not harvest an empty take");
    QVERIFY2(body.contains("isActive()"),
             "a rescue on a dead camera answers false so the session aborts");
}

void TstQtCaptureSources::videoHarvestLeavesTempAndDoesNotReadAll()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    const QByteArray hdr = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.h"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(cpp.contains("tempPath = p"), "video harvest fills tempPath");
    const QString text = QString::fromUtf8(cpp);
    QRegularExpression videoBeforeReadAll(
        QStringLiteral("if \\(kind == MediaKind::Video\\)\\s*\\{"
                       "[\\s\\S]{0,160}tempPath[\\s\\S]{0,240}return"));
    QVERIFY2(videoBeforeReadAll.match(text).hasMatch(),
             "video harvest must return before readAll");
    QVERIFY2(!hdr.contains("posterBytes"), "poster lives on MediaTake");
    QVERIFY2(!hdr.contains("clipCapped()"), "clipCapped lives on MediaTake");
    QVERIFY2(!hdr.contains("durationMs()"), "duration lives on MediaTake");
    QVERIFY2(hdr.contains("sample()"), "sample is the live clip UI");
    QVERIFY2(hdr.contains("abort()"), "hang abort must reset impl");
    QVERIFY2(!cpp.contains("QElapsedTimer"), "K39");
    QVERIFY2(!cpp.contains("class VideoSource"), "K34");
    QRegularExpression unusedPath(
        QStringLiteral("if \\(kind == MediaKind::Video\\)\\s*\\{"
                       "[\\s\\S]{0,240}p != path[\\s\\S]{0,160}return"));
    QVERIFY2(unusedPath.match(text).hasMatch(),
             "video harvest must remove unused setOutputLocation path");
}

void TstQtCaptureSources::abortRemovesActualLocationAndKeepsPreviewCamera()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture-qt/QtMediaSource.cpp"));
    const QString text = QString::fromUtf8(cpp);
    QRegularExpression abortActual(
        QStringLiteral("void QtMediaSource::abort\\(\\)[\\s\\S]{0,900}actualLocation"));
    QVERIFY2(abortActual.match(text).hasMatch(),
             "abort must remove recorder actualLocation like the dtor");
    QRegularExpression abortKeepPreview(
        QStringLiteral("void QtMediaSource::abort\\(\\)[\\s\\S]{0,1200}previewing"
                       "[\\s\\S]{0,400}dropRecorder"));
    QVERIFY2(abortKeepPreview.match(text).hasMatch(),
             "abort must drop the hung recorder without resetting a live preview camera");
}

void TstQtCaptureSources::screenMediaReadsAFileAndDecodesNoFrameFromOne()
{
    // Brief 19 PR 6, K9. Offscreen, with no camera and no decoder for a file
    // that is not a video, every answer is the fail-closed one: bytes come back
    // because reading a file is reading a file, and no frame comes back, which
    // is what holds a clip back.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = QDir(dir.path()).filePath(QStringLiteral("clip.mp4"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArrayLiteral("this is not a video container"));
    file.close();

    QtScreenMedia media;
    QCOMPARE(media.bytes(path), QByteArrayLiteral("this is not a video container"));
    QVERIFY(media.frames(path, {0, 1000}).isEmpty());

    // A path that is not there at all, and one that is empty.
    const QString missing = QDir(dir.path()).filePath(QStringLiteral("gone.mp4"));
    QVERIFY(media.frames(missing, {0}).isEmpty());
    QVERIFY(media.frames(QString(), {0}).isEmpty());
    QVERIFY(media.bytes(missing).isEmpty());

    // The scene-change hint is inherited and still says nothing, which costs
    // samples and can never cost a hold.
    QVERIFY(media.sceneChangesMs(path).isEmpty());
}

void TstQtCaptureSources::screenMediaAsksNothingWhenNoTimeIsNamed()
{
    // VideoSampler answers no times for a duration it will not sample - a
    // negative one, or one longer than four hours. Nothing is opened for those.
    QtScreenMedia media;
    QVERIFY(media.frames(QStringLiteral("anything.mp4"), {}).isEmpty());
}

void TstQtCaptureSources::screenMediaSourcePinsTheSinkAndTheFailClosedShape()
{
    const QByteArray source =
        readRepo(QStringLiteral("client/capture-qt/QtScreenMedia.cpp"));
    QVERIFY(!source.isEmpty());
    // It decodes through a sink, and it never plays: playing would decode every
    // frame between the sample times, which is the cost K9's cadence avoids.
    QVERIFY(source.contains("QVideoSink"));
    QVERIFY(source.contains("player->pause()"));
    QVERIFY2(!source.contains("->play()"), "a screening decode never plays");
    // TDD 01 Phase 3 item 15 / C7: no nested event loop. The decode runs on a
    // worker thread that owns its own loop and is joined before this call
    // returns; it never pumps the caller's queue. verify-ui step 1c is the
    // gate, and this is the reason written down beside the code.
    QVERIFY(source.contains("QThread"));
    QVERIFY2(!source.contains("processEvents"), "a synchronous getter never pumps the caller");
    QVERIFY2(!source.contains("QEventLoop"), "C7: no nested event loop in production code");
    // Every wait is bounded. An unbounded one hangs the gallery on exactly the
    // machines that cannot decode at all.
    QVERIFY(source.contains("kClipBudgetMs"));
    QVERIFY(source.contains("kQuitBudgetMs"));
    QVERIFY(source.contains("tryAcquire"));
    // No network anywhere near a decoder.
    QVERIFY(!source.contains("QNetwork"));

    const QByteArray header =
        readRepo(QStringLiteral("client/capture-qt/QtScreenMedia.h"));
    QVERIFY(!header.isEmpty());
    // bytes() is inherited, not re-implemented: one read of a file, one story
    // about what an unreadable one looks like.
    QVERIFY(header.contains("public FileScreenMedia"));
    QVERIFY2(!header.contains("QByteArray bytes("),
             "bytes() must stay FileScreenMedia's");
}

void TstQtCaptureSources::screenMediaIsOnTheAppTargetAndNotOnTheClientLibrary()
{
    const QByteArray appCmake = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY(appCmake.contains("TripPlannerMediaQt"));
    const QByteArray mediaQt = readRepo(QStringLiteral("client/capture-qt/CMakeLists.txt"));
    QVERIFY(mediaQt.contains("QtScreenMedia.cpp"));

    const QByteArray clientCmake = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!clientCmake.contains("QtScreenMedia"),
             "TripPlannerClient must not compile the Multimedia decoder");
    QVERIFY2(!clientCmake.contains("Qt6::Multimedia"),
             "TripPlannerClient must not link Qt6::Multimedia");

    // The production root installs the decoder, not the read-only source. With
    // FileScreenMedia in main.cpp every clip is held back forever, which is safe
    // and is not the product.
    const QByteArray main = readRepo(QStringLiteral("app/AppServices.cpp"));
    QVERIFY(main.contains("static QtScreenMedia screenMedia;"));
    QVERIFY2(!main.contains("FileScreenMedia"),
             "the app root installs the decoding source");
}

QTEST_MAIN(TstQtCaptureSources)
#include "tst_qt_capture_sources.moc"
