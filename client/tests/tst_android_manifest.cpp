// Android package source: manifest, eight permissions, and the ORT gradle pin.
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
    void manifestDeclaresMinSdk33();
    void manifestDeclaresTargetSdk35();
    void manifestDeclaresAllEightPermissions();
    void manifestRefusesForbiddenPermissions();
    void gradleFilesExist();
    void gradleDeclaresOnnxRuntimeCoordinate();
    void gradleRequiresTpOnnxRuntimeVersionProperty();
    void gradleContainsNoVersionLiteral();

private:
    static QString clientRoot();
    static QString androidDir();
    static QString manifestPath();
    static QByteArray readManifest();
    static QByteArray readAllGradle();
};

QString TstAndroidManifest::clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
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

void TstAndroidManifest::manifestDeclaresMinSdk33()
{
    const QByteArray text = readManifest();
    QVERIFY(text.contains("<uses-sdk"));
    QVERIFY(text.contains("android:minSdkVersion=\"33\""));
}

void TstAndroidManifest::manifestDeclaresTargetSdk35()
{
    const QByteArray text = readManifest();
    QVERIFY(text.contains("<uses-sdk"));
    QVERIFY(text.contains("android:targetSdkVersion=\"35\""));
}

void TstAndroidManifest::manifestDeclaresAllEightPermissions()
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
    QVERIFY(!text.contains("ACCESS_FINE_LOCATION"));
    QVERIFY(!text.contains("ACCESS_COARSE_LOCATION"));
    QVERIFY(!text.contains("ACCESS_BACKGROUND_LOCATION"));
    QVERIFY(!text.contains("ACCESS_MEDIA_LOCATION"));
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
    QVERIFY(!text.contains("1.20.1"));
}

QTEST_MAIN(TstAndroidManifest)
#include "tst_android_manifest.moc"
