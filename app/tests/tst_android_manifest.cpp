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
    void manifestDeclaresForegroundMicrophoneService();
    void voiceCaptureForegroundServiceEnforcesMicPermissionAndType();
    void mediaPermissionHelperBatchesApi34VisualPermissions();
    void pushTokenBridgePersistsAndDeliversFcmTokensToNative();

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

void TstAndroidManifest::manifestDeclaresForegroundMicrophoneService()
{
    const QByteArray text = readManifest();
    QVERIFY(text.contains("android:name=\"android.permission.FOREGROUND_SERVICE\""));
    QVERIFY(text.contains("android:name=\"android.permission.FOREGROUND_SERVICE_MICROPHONE\""));
    QVERIFY(text.contains("android:name=\"com.kelbyvp.tripplanner.VoiceCaptureForegroundService\""));
    QVERIFY(text.contains("android:foregroundServiceType=\"microphone\""));
    QVERIFY(text.contains("android:exported=\"false\""));
    // Keep the custom-scheme Android Drive OAuth intent-filter intact.
    QVERIFY(text.contains("com.googleusercontent.apps.947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0"));
}

void TstAndroidManifest::voiceCaptureForegroundServiceEnforcesMicPermissionAndType()
{
    const QString servicePath = QDir(androidDir()).filePath(
        QStringLiteral("src/com/kelbyvp/tripplanner/VoiceCaptureForegroundService.java"));
    QVERIFY2(QFileInfo(servicePath).isFile(),
             "VoiceCaptureForegroundService.java must sit under android/src/com/kelbyvp/tripplanner/");
    QFile serviceFile(servicePath);
    QVERIFY(serviceFile.open(QIODevice::ReadOnly));
    const QByteArray src = serviceFile.readAll();
    QVERIFY(src.contains("package com.kelbyvp.tripplanner;"));
    QVERIFY(src.contains("extends Service"));
    QVERIFY(src.contains("android.permission.RECORD_AUDIO"));
    QVERIFY(src.contains("FOREGROUND_SERVICE_TYPE_MICROPHONE"));
    QVERIFY(src.contains("startForeground"));
    QVERIFY(src.contains("STOP_FOREGROUND_REMOVE"));
}

void TstAndroidManifest::mediaPermissionHelperBatchesApi34VisualPermissions()
{
    const QString helperPath = QDir(androidDir()).filePath(
        QStringLiteral("src/com/kelbyvp/tripplanner/MediaPermissionHelper.java"));
    QVERIFY2(QFileInfo(helperPath).isFile(),
             "MediaPermissionHelper.java must sit under android/src/com/kelbyvp/tripplanner/");
    QFile helperFile(helperPath);
    QVERIFY(helperFile.open(QIODevice::ReadOnly));
    const QByteArray src = helperFile.readAll();
    QVERIFY(src.contains("package com.kelbyvp.tripplanner;"));
    QVERIFY(src.contains("android.permission.READ_MEDIA_IMAGES"));
    QVERIFY(src.contains("android.permission.READ_MEDIA_VIDEO"));
    QVERIFY(src.contains("android.permission.READ_MEDIA_VISUAL_USER_SELECTED"));
    QVERIFY(src.contains("Build.VERSION.SDK_INT"));
    QVERIFY(src.contains("34"));
    QVERIFY(src.contains("checkSelfPermission"));
    QVERIFY(src.contains("requestPermissions"));
    QVERIFY(src.contains("Looper.getMainLooper()"));
}

void TstAndroidManifest::pushTokenBridgePersistsAndDeliversFcmTokensToNative()
{
    const QString bridgePath = QDir(androidDir()).filePath(
        QStringLiteral("src/com/kelbyvp/tripplanner/PushTokenBridge.java"));
    QVERIFY2(QFileInfo(bridgePath).isFile(),
             "PushTokenBridge.java must sit under android/src/com/kelbyvp/tripplanner/");
    QFile bridgeFile(bridgePath);
    QVERIFY(bridgeFile.open(QIODevice::ReadOnly));
    const QByteArray src = bridgeFile.readAll();
    QVERIFY(src.contains("package com.kelbyvp.tripplanner;"));
    QVERIFY(src.contains("native void nativeOnPushToken(String token)"));
    QVERIFY(src.contains("SharedPreferences"));
    QVERIFY(src.contains("fcm_registration_token"));
    QVERIFY(src.contains("markNativeReady"));
    QVERIFY(src.contains("Looper.getMainLooper()"));
}

QTEST_MAIN(TstAndroidManifest)
#include "tst_android_manifest.moc"
