// Brief 15 PR 3. QtMediaSource offscreen probe and structural pins (K20, K27).
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>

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
    void verifyUiExemptsExactMediaSourceFile();
    void exemptionIsNotAWildcard();
    void doesNotFinalizeOnApplicationState();
    void sourceLivesUnderClientCaptureWithoutNetwork();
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
    QByteArray bytes;
    QCOMPARE(src.stop(&bytes), false);
    QCOMPARE(src.captureStill(&bytes), false);
    QCOMPARE(src.clipCapped(), false);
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
}

QTEST_MAIN(TstQtCaptureSources)
#include "tst_qt_capture_sources.moc"
