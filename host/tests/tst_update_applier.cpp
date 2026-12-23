#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "../UpdateApplier.h"
#include "../AndroidPackageInstaller.h"

class TstUpdateApplier : public QObject
{
    Q_OBJECT

private slots:
    void targetDownloadPathUsesPlatformExtensionAndSanitizesVersion();
    void windowsApplyPackageValidatesFormatAndRejectsApk();
    void desktopApplyPackageFailsClosed();
    void constructorIsReachable();
    void androidInstallerRefusesOffAndroid();
    void innoSilentArgsAndZipSwapScriptMatchWindowsUpdateContract();
};

void TstUpdateApplier::targetDownloadPathUsesPlatformExtensionAndSanitizesVersion()
{
    const QString androidPath = UpdateApplier::targetDownloadPath(
        QStringLiteral("0.6.8"), QUrl(), UpdatePlatform::AndroidArm64);
    QVERIFY(androidPath.endsWith(QStringLiteral("TripPlanner-0.6.8.apk")));
    QVERIFY(androidPath.contains(QStringLiteral("updates")));
    QVERIFY(QFileInfo(androidPath).dir().exists());

    const QString winDefault = UpdateApplier::targetDownloadPath(
        QStringLiteral("0.6.8"), QUrl(), UpdatePlatform::WindowsX64);
    QVERIFY(winDefault.endsWith(QStringLiteral("TripPlanner-0.6.8.exe")));

    const QString winZip = UpdateApplier::targetDownloadPath(
        QStringLiteral("0.6.8"),
        QUrl(QStringLiteral("https://example.com/TripPlanner-win64.zip")),
        UpdatePlatform::WindowsX64);
    QVERIFY(winZip.endsWith(QStringLiteral("TripPlanner-0.6.8.zip")));

    const QString traversal = UpdateApplier::targetDownloadPath(
        QStringLiteral("../../evil"), QUrl(), UpdatePlatform::WindowsX64);
    QCOMPARE(QFileInfo(traversal).dir().absolutePath(), QFileInfo(winDefault).dir().absolutePath());
    QVERIFY(!QFileInfo(traversal).fileName().contains(QStringLiteral("..")));
}

void TstUpdateApplier::windowsApplyPackageValidatesFormatAndRejectsApk()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QString err;
    QVERIFY(!UpdateApplier::applyWindowsPackage(dir.filePath(QStringLiteral("missing.exe")), &err, true));
    QVERIFY(err.contains(QStringLiteral("does not exist")));

    const QString apkPath = dir.filePath(QStringLiteral("TripPlanner.apk"));
    QFile apk(apkPath);
    QVERIFY(apk.open(QIODevice::WriteOnly));
    apk.write("apk");
    apk.close();
    QVERIFY(!UpdateApplier::applyWindowsPackage(apkPath, &err, true));
    QVERIFY(err.contains(QStringLiteral("APK")));

    const QString exePath = dir.filePath(QStringLiteral("TripPlannerSetup.exe"));
    QFile exe(exePath);
    QVERIFY(exe.open(QIODevice::WriteOnly));
    exe.write("MZ");
    exe.close();
    QVERIFY(UpdateApplier::applyWindowsPackage(exePath, &err, true));
}

void TstUpdateApplier::desktopApplyPackageFailsClosed()
{
#if defined(Q_OS_ANDROID)
    QSKIP("Desktop-only applyPackage guard");
#else
    QString err;
    QVERIFY(!UpdateApplier::applyPackage(QStringLiteral("/tmp/fake-nonexistent.apk"), &err));
    QVERIFY(!err.isEmpty());
    QVERIFY(!UpdateApplier::applyPackage(QStringLiteral("/tmp/fake-nonexistent.apk"), nullptr));
#endif
}

void TstUpdateApplier::constructorIsReachable()
{
    UpdateApplier applier;
    Q_UNUSED(applier);
}

void TstUpdateApplier::androidInstallerRefusesOffAndroid()
{
#if defined(Q_OS_ANDROID)
    QSKIP("Desktop arm of the Android installer");
#else
    AndroidPackageInstaller installer;
    QString err;
    QVERIFY(!installer.apply(QStringLiteral("/tmp/fake.apk"), &err));
    QCOMPARE(err, QStringLiteral("In-app automatic install is supported directly on Android."));
    QVERIFY(!installer.apply(QStringLiteral("/tmp/fake.apk"), nullptr));
#endif
}

void TstUpdateApplier::innoSilentArgsAndZipSwapScriptMatchWindowsUpdateContract()
{
    const QStringList args = UpdateApplier::innoSilentInstallArgs();
    QVERIFY(args.contains(QStringLiteral("/VERYSILENT")));
    QVERIFY(args.contains(QStringLiteral("/SUPPRESSMSGBOXES")));
    QVERIFY(args.contains(QStringLiteral("/NORESTART")));
    QVERIFY(args.contains(QStringLiteral("/CLOSEAPPLICATIONS")));
    QVERIFY(args.contains(QStringLiteral("/RESTARTAPPLICATIONS")));

    const QString script = UpdateApplier::buildWindowsZipSwapScript(
        QStringLiteral("C:/Users/kelby/AppData/Local/TripPlanner/updates/TripPlanner-1.0.0.zip"),
        QStringLiteral("C:/Users/kelby/AppData/Local/Programs/TripPlanner"),
        4242,
        QStringLiteral("TripPlannerApp.exe"));
    QVERIFY(script.contains(QStringLiteral("Get-Process -Id 4242")));
    QVERIFY(script.contains(QStringLiteral("Expand-Archive")));
    QVERIFY(script.contains(QStringLiteral("TripPlannerApp.exe")));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString zipPath = dir.filePath(QStringLiteral("TripPlanner-1.0.0.zip"));
    QFile zip(zipPath);
    QVERIFY(zip.open(QIODevice::WriteOnly));
    zip.write("PK\x03\x04");
    zip.close();
    QString err;
    QVERIFY(UpdateApplier::applyWindowsPackage(zipPath, &err, true));
}

QTEST_MAIN(TstUpdateApplier)
#include "tst_update_applier.moc"
