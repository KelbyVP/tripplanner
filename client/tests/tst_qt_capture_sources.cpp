// Brief 15 PR 3. QtMediaSource offscreen probe and structural pins (K20, K27).
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>

#include "capture/QtMediaSource.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

QString mediaPath()
{
    return QDir(QStringLiteral(TP_REPO_ROOT))
        .filePath(QStringLiteral("client/capture/QtMediaSource.cpp"));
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
    void videoHarvestLeavesTempAndDoesNotReadAll();
    void abortRemovesActualLocationAndKeepsPreviewCamera();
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
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(cpp.contains("1920"), "default request is 1920 wide");
    QVERIFY2(cpp.contains("1080"), "default request is 1080 high");
    QVERIFY2(cpp.contains("60"), "default request is 60 fps");
    QVERIFY2(cpp.contains("hvc1"), "HEVC fourcc is hvc1");
    QVERIFY2(cpp.contains("avc1"), "H.264 fallback fourcc is avc1");
    QVERIFY2(cpp.contains("HEVC") || cpp.contains("H265"),
             "must request HEVC when QMediaFormat supports it");
    QVERIFY2(cpp.contains("H.264") || cpp.contains("H264"),
             "must fall back to H.264");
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
    QVERIFY2(!cpp.contains("videoInputs"),
             "probe must not key on videoInputs()");
}

void TstQtCaptureSources::videoStillDoesNotStealRecorderPayload()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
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
}

void TstQtCaptureSources::exemptionIsNotAWildcard()
{
    const QByteArray text = readRepo(QStringLiteral("tools/verify-ui.ps1"));
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY2(!text.contains("QtMedia*.cpp"), "exemption uses a QtMedia* wildcard");
    QVERIFY2(!text.contains("*MediaSource*"), "exemption uses a *MediaSource* wildcard");
}

void TstQtCaptureSources::doesNotFinalizeOnApplicationState()
{
    QtMediaSource src;
    src.applicationStateChanged();
    QCOMPARE(src.probe(), false);

    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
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
    QVERIFY2(abs.contains(QStringLiteral("/client/capture/")),
             "QtMediaSource.cpp must live under client/capture/");

    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
    const QByteArray hdr = readRepo(QStringLiteral("client/capture/QtMediaSource.h"));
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
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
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
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
    const QByteArray hdr = readRepo(QStringLiteral("client/capture/QtMediaSource.h"));
    QVERIFY2(!cpp.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY2(cpp.contains("92"), "JPEG quality must be 92");
    QVERIFY2(cpp.contains("0x0112"), "must write EXIF Orientation tag 0x0112");
    QVERIFY2(cpp.contains("0xE1"), "must write JPEG APP1 marker");
    QVERIFY2(!cpp.contains("OffsetTimeOriginal"),
             "must not write OffsetTimeOriginal");
    QVERIFY2(!cpp.contains("processEvents"), "captureStill must not pump events");
    QVERIFY2(!cpp.contains("QEventLoop"), "QEventLoop is a verify-ui FAIL");
    QVERIFY2(!cpp.contains("videoInputs"),
             "probe must not key on videoInputs()");
    QVERIFY2(!hdr.contains("QCamera"), "header must not name QCamera");
    QVERIFY2(!hdr.contains("QImageCapture"), "header must not name QImageCapture");
    QVERIFY2(!hdr.contains("QMediaRecorder"), "header must not name QMediaRecorder");
    QVERIFY2(!hdr.contains("QAudioInput"), "header must not name QAudioInput");
}

void TstQtCaptureSources::videoHarvestLeavesTempAndDoesNotReadAll()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
    const QByteArray hdr = readRepo(QStringLiteral("client/capture/QtMediaSource.h"));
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
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/QtMediaSource.cpp"));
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

QTEST_MAIN(TstQtCaptureSources)
#include "tst_qt_capture_sources.moc"
