// Android package source: manifest, the required permissions, and the ORT gradle pin.
// Source-tree files, not qrc.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

class TstAndroidManifest : public QObject
{
    Q_OBJECT

private slots:
    void androidDirectoryExists();
    void manifestExists();
    void manifestDeclaresPackage();
    void manifestOmitsUsesSdk();
    void manifestDeclaresRequiredPermissions();
    void manifestRefusesForbiddenPermissions();
    void notificationPermissionHelperRequestsPostNotificationsOnApi33Plus();
    void gradleFilesExist();
    void gradleDeclaresOnnxRuntimeCoordinate();
    void gradleRequiresTpOnnxRuntimeVersionProperty();
    void gradleContainsNoVersionLiteral();
    void gradleLegacyPackagingIsARealBoolean();

private:
    static QString clientRoot();
    static QString androidDir();
    static QString manifestPath();
    static QByteArray readManifest();
    static QByteArray readAllGradle();
};

QString TstAndroidManifest::clientRoot()
{
    return QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/app");
}

QString TstAndroidManifest::androidDir()
{
    return QDir(clientRoot()).filePath(QStringLiteral("android"));
}

QString TstAndroidManifest::manifestPath()
{
    return QDir(androidDir()).filePath(QStringLiteral("AndroidManifest.xml"));
}

QByteArray TstAndroidManifest::readManifest()
{
    QFile f(manifestPath());
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

QByteArray TstAndroidManifest::readAllGradle()
{
    QByteArray all;
    QDirIterator it(androidDir(), QStringList{QStringLiteral("*.gradle")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QFile f(it.next());
        if (!f.open(QIODevice::ReadOnly))
            continue;
        all += f.readAll();
    }
    return all;
}

void TstAndroidManifest::androidDirectoryExists()
{
    QVERIFY(QFileInfo(androidDir()).isDir());
}

void TstAndroidManifest::manifestExists()
{
    QVERIFY(QFileInfo(manifestPath()).isFile());
}

void TstAndroidManifest::manifestDeclaresPackage()
{
    const QByteArray text = readManifest();
    QVERIFY(text.contains("package=\"com.kelbyvp.tripplanner\""));
}

void TstAndroidManifest::manifestOmitsUsesSdk()
{
    // AGP 9.0.0 rejects <uses-sdk> in the main manifest. Min/target live in CMake.
    const QByteArray text = readManifest();
    QVERIFY(!text.contains("<uses-sdk"));
}

void TstAndroidManifest::manifestDeclaresRequiredPermissions()
{
    const QByteArray text = readManifest();
    const char *perms[] = {
        "android.permission.CAMERA",
        "android.permission.RECORD_AUDIO",
        "android.permission.READ_MEDIA_IMAGES",
        "android.permission.READ_MEDIA_VIDEO",
        "android.permission.READ_MEDIA_VISUAL_USER_SELECTED",
        "android.permission.INTERNET",
        "android.permission.POST_NOTIFICATIONS",
        "android.permission.ACCESS_NETWORK_STATE",
        // QtLocationSource requests these for the camera geotag.
        "android.permission.ACCESS_FINE_LOCATION",
        "android.permission.ACCESS_COARSE_LOCATION",
    };
    for (const char *perm : perms) {
        const QByteArray needle = QByteArray("android:name=\"") + perm + '"';
        QVERIFY2(text.contains(needle), perm);
    }
}

void TstAndroidManifest::manifestRefusesForbiddenPermissions()
{
    QVERIFY(QFileInfo(manifestPath()).isFile());
    const QByteArray text = readManifest();
    QVERIFY(!text.contains("READ_EXTERNAL_STORAGE"));
    QVERIFY(!text.contains("WRITE_EXTERNAL_STORAGE"));
    QVERIFY(!text.contains("ACCESS_BACKGROUND_LOCATION"));
    QVERIFY(!text.contains("ACCESS_MEDIA_LOCATION"));
}

void TstAndroidManifest::notificationPermissionHelperRequestsPostNotificationsOnApi33Plus()
{
    const QString helperPath = QDir(androidDir()).filePath(
        QStringLiteral("src/com/kelbyvp/tripplanner/NotificationPermission.java"));
    QVERIFY2(QFileInfo(helperPath).isFile(),
             "NotificationPermission.java must sit under android/src/com/kelbyvp/tripplanner/");
    QFile helper(helperPath);
    QVERIFY(helper.open(QIODevice::ReadOnly));
    const QByteArray src = helper.readAll();
    QVERIFY(src.contains("package com.kelbyvp.tripplanner;"));
    QVERIFY(src.contains("android.permission.POST_NOTIFICATIONS"));
    QVERIFY(src.contains("Build.VERSION.SDK_INT"));
    QVERIFY(src.contains("33"));
    QVERIFY(src.contains("checkSelfPermission"));
    QVERIFY(src.contains("PackageManager.PERMISSION_GRANTED"));
    QVERIFY(src.contains("requestPermissions"));
    QVERIFY(src.contains("Looper.getMainLooper()"));
}

void TstAndroidManifest::gradleFilesExist()
{
    QVERIFY(QFileInfo(QDir(androidDir()).filePath(QStringLiteral("build.gradle"))).isFile());
}

void TstAndroidManifest::gradleDeclaresOnnxRuntimeCoordinate()
{
    const QByteArray text = readAllGradle();
    QVERIFY(text.contains("com.microsoft.onnxruntime:onnxruntime-android"));
    QVERIFY(text.contains("${tpOnnxRuntimeVersion}"));
}

void TstAndroidManifest::gradleRequiresTpOnnxRuntimeVersionProperty()
{
    const QByteArray text = readAllGradle();
    QVERIFY(text.contains("project.findProperty(\"tpOnnxRuntimeVersion\")"));
    QVERIFY(text.contains("throw new GradleException"));
    QVERIFY(text.contains("tpOnnxRuntimeVersion is unset"));
    QVERIFY(text.contains("trim().isEmpty()"));
}

void TstAndroidManifest::gradleContainsNoVersionLiteral()
{
    const QByteArray text = readAllGradle();
    QVERIFY(!text.isEmpty());
    QVERIFY(!text.contains("1.21.0"));
}

void TstAndroidManifest::gradleLegacyPackagingIsARealBoolean()
{
    // gradle.properties stores legacyPackaging as the text "false". Groovy's
    // boolean coercion treats any non-empty string as true, so assigning that
    // property raw turns legacy packaging on and deflates every native
    // library. The loader then extracts them instead of mapping the APK.
    const QByteArray text = readAllGradle();
    QVERIFY(text.contains("toBoolean()"));
    QVERIFY(!text.contains("useLegacyPackaging = legacyPackaging\n"));
    QVERIFY(!text.contains("useLegacyPackaging = legacyPackaging\r\n"));
}

QTEST_MAIN(TstAndroidManifest)
#include "tst_android_manifest.moc"
