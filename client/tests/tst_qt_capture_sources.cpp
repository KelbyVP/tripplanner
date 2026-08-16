// Offscreen probe of QtMediaSource. Compiles the wrapper, not via Core.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "QtMediaSource.h"

class TstQtCaptureSources : public QObject
{
    Q_OBJECT

private slots:
    void probeIsFalseOffscreen();
    void micDeniedOffscreen();
    void cameraStaysInert();
    void startPhotoAndVideoAreInert();
    void startVoiceWithoutHardwareFails();
    void startUnknownKindFails();
    void stopWithoutStartIsEmpty();
    void takePhotoAndPosterAreEmpty();
    void durationAndLevelAreZeroWhenIdle();
    void wrapperDoesNotFinalizeOnAppState();
    void encodeTargetIsAacM4a48kMono64k();
    void wrapperMetersWithoutSecondCaptureClient();
    void beginVoiceWaitDoesNotSwallowRelease();
    void wrapperHasNoNetworkTokens();
    void wrapperIsNotInCoreSources();
    void appTargetCompilesTheWrapper();
    void appMainWiresTheWrapper();
    void verifyUiSkipsTheWrapper();

private:
    static QString clientRoot();
    static QByteArray readFile(const QString &rel);
};

QString TstQtCaptureSources::clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
}

QByteArray TstQtCaptureSources::readFile(const QString &rel)
{
    QFile f(QDir(clientRoot()).filePath(rel));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

void TstQtCaptureSources::probeIsFalseOffscreen()
{
    QCOMPARE(qgetenv("QT_QPA_PLATFORM"), QByteArrayLiteral("offscreen"));
    QtMediaSource src;
    QVERIFY(!src.probe());
}

void TstQtCaptureSources::micDeniedOffscreen()
{
    QtMediaSource src;
    QVERIFY(!src.probe());
    QVERIFY(!src.micGranted());
}

void TstQtCaptureSources::cameraStaysInert()
{
    QtMediaSource src;
    QVERIFY(!src.cameraGranted());
}

void TstQtCaptureSources::startPhotoAndVideoAreInert()
{
    QtMediaSource src;
    QVERIFY(!src.start(QStringLiteral("photo")));
    QVERIFY(!src.start(QStringLiteral("video")));
    QVERIFY(src.stop().isEmpty());
    QVERIFY(src.takePhoto().isEmpty());
    QVERIFY(src.posterJpeg().isEmpty());
}

void TstQtCaptureSources::startVoiceWithoutHardwareFails()
{
    QtMediaSource src;
    QVERIFY(!src.probe());
    QVERIFY(!src.start(QStringLiteral("voice")));
    QVERIFY(src.stop().isEmpty());
    QCOMPARE(src.durationMs(), 0);
    QCOMPARE(src.level(), 0.0);
}

void TstQtCaptureSources::startUnknownKindFails()
{
    QtMediaSource src;
    QVERIFY(!src.start(QString()));
    QVERIFY(!src.start(QStringLiteral("nope")));
}

void TstQtCaptureSources::stopWithoutStartIsEmpty()
{
    QtMediaSource src;
    QVERIFY(src.stop().isEmpty());
}

void TstQtCaptureSources::takePhotoAndPosterAreEmpty()
{
    QtMediaSource src;
    QVERIFY(src.takePhoto().isEmpty());
    QVERIFY(src.posterJpeg().isEmpty());
}

void TstQtCaptureSources::durationAndLevelAreZeroWhenIdle()
{
    QtMediaSource src;
    QCOMPARE(src.durationMs(), 0);
    QCOMPARE(src.level(), 0.0);
}

void TstQtCaptureSources::wrapperDoesNotFinalizeOnAppState()
{
    const QByteArray text = readFile(QStringLiteral("src/capture/QtMediaSource.cpp"));
    QVERIFY2(!text.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY(!text.contains("applicationStateChanged"));
    QVERIFY(!text.contains("ApplicationSuspended"));
    QVERIFY(!text.contains("ApplicationInactive"));
    QVERIFY(!text.contains("ApplicationHidden"));
}

void TstQtCaptureSources::encodeTargetIsAacM4a48kMono64k()
{
    const QByteArray text = readFile(QStringLiteral("src/capture/QtMediaSource.cpp"));
    QVERIFY2(!text.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY(text.contains("Mpeg4Audio"));
    QVERIFY(text.contains("AAC"));
    QVERIFY(text.contains("48000"));
    QVERIFY(text.contains("setAudioChannelCount(1)"));
    QVERIFY(text.contains("64000"));
    QVERIFY(text.contains("ConstantBitRateEncoding"));
    QVERIFY(!text.contains("setQuality"));
}

void TstQtCaptureSources::wrapperMetersWithoutSecondCaptureClient()
{
    const QByteArray text = readFile(QStringLiteral("src/capture/QtMediaSource.cpp"));
    QVERIFY2(!text.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY(!text.contains("QAudioSource"));
    QVERIFY(text.contains("errorOccurred"));
}

void TstQtCaptureSources::beginVoiceWaitDoesNotSwallowRelease()
{
    const QByteArray text = readFile(QStringLiteral("src/capture/QtMediaSource.cpp"));
    QVERIFY2(!text.isEmpty(), "QtMediaSource.cpp is missing");
    // A press-release during the wait must not run stopVoice while idle.
    QVERIFY(text.contains("ExcludeUserInputEvents"));
    QVERIFY(text.contains("recorderState() != QMediaRecorder::RecordingState"));
    QVERIFY(text.contains("errorOccurred"));
    QVERIFY(!text.contains("QObject::disconnect"));
    QVERIFY(!text.contains("disconnect(conn)"));
    // Timeout without RecordingState is not a take.
    QVERIFY(!text.contains(
        "if (failed || recorder->error() != QMediaRecorder::NoError)"));
}

void TstQtCaptureSources::wrapperHasNoNetworkTokens()
{
    const QByteArray text = readFile(QStringLiteral("src/capture/QtMediaSource.cpp"));
    QVERIFY2(!text.isEmpty(), "QtMediaSource.cpp is missing");
    QVERIFY(!text.contains("QNetwork"));
    QVERIFY(!text.contains("PocketBase"));
    QVERIFY(!text.contains(":8091"));
    QVERIFY(!text.contains("http://"));
    QVERIFY(!text.contains("https://"));
}

void TstQtCaptureSources::wrapperIsNotInCoreSources()
{
    const QByteArray cmake = readFile(QStringLiteral("CMakeLists.txt"));
    QVERIFY2(!cmake.isEmpty(), "client/CMakeLists.txt is missing");
    const int start = cmake.indexOf("set(TP_SOURCES");
    QVERIFY(start >= 0);
    const int end = cmake.indexOf(')', start);
    QVERIFY(end > start);
    const QByteArray sources = cmake.mid(start, end - start);
    QVERIFY(!sources.contains("QtMediaSource.cpp"));
    QVERIFY(!cmake.contains("TripPlannerCore")
            || !QByteArray(cmake).contains("TripPlannerCore PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Multimedia"));
}

void TstQtCaptureSources::appTargetCompilesTheWrapper()
{
    const QByteArray cmake = readFile(QStringLiteral("CMakeLists.txt"));
    QVERIFY2(!cmake.isEmpty(), "client/CMakeLists.txt is missing");
    QVERIFY(cmake.contains("QtMediaSource.cpp"));
    QVERIFY(cmake.contains("Multimedia"));
    QVERIFY(cmake.contains("Qt6::Multimedia"));
    QVERIFY(cmake.contains("TripPlannerCore must not link Qt Multimedia"));
    const QByteArray tests = readFile(QStringLiteral("tests/CMakeLists.txt"));
    QVERIFY(tests.contains("tst_qt_capture_sources"));
    QVERIFY(tests.contains("QtMediaSource.cpp"));
    QVERIFY(tests.contains("Qt6::Multimedia"));
}

void TstQtCaptureSources::appMainWiresTheWrapper()
{
    const QByteArray mainCpp = readFile(QStringLiteral("src/main.cpp"));
    QVERIFY2(!mainCpp.isEmpty(), "src/main.cpp is missing");
    QVERIFY(mainCpp.contains("QtMediaSource"));
    QVERIFY(mainCpp.contains("setSources"));
    QVERIFY(!mainCpp.contains("QNetwork"));
    QVERIFY(!mainCpp.contains("QtMultimedia"));
}

void TstQtCaptureSources::verifyUiSkipsTheWrapper()
{
    const QByteArray text = readFile(QStringLiteral("tools/verify-ui.ps1"));
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY(text.contains("-ieq \"QtMediaSource.cpp\"")
            || text.contains("-eq \"QtMediaSource.cpp\""));
    QVERIFY(!text.contains("QtMedia*.cpp"));
    // Bare QMedia matches the QtMediaSource type name in main.cpp.
    QVERIFY(!text.contains("\"QtMultimedia|QMedia|QAudio\""));
    QVERIFY(text.contains("\\bQMedia"));
}

QTEST_MAIN(TstQtCaptureSources)
#include "tst_qt_capture_sources.moc"
