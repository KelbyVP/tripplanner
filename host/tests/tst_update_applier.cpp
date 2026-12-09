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

QTEST_MAIN(TstUpdateApplier)
#include "tst_update_applier.moc"
