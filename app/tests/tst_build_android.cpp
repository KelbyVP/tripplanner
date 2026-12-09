// Phase P.3: build-android.ps1 exists, reads the CMake pin, fails closed.
// Source-tree files, not qrc.
#include "ExpandJoinedScripts.h"
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>

class TstBuildAndroid : public QObject
{
    Q_OBJECT

private slots:
    void scriptExists();
    void scriptReadsPinWithOneRegex();
    void scriptContainsNoVersionLiteral();
    void scriptPassesGradleProperty();
    void scriptNeverInvokesAdb();
    void scriptRunsStage1Steps();
    void scriptFindsDeploymentSettingsRecursively();
    void scriptDerivesAndroidBuildFromJsonDir();
    void scriptSearchesUtf16InAppLibrary();
    void scriptPageAlignsStoredNativeLibraries();
    void failClosedOnMissingPin();
    void failClosedOnEmptyPin();
    void releaseKeystoreAndV2V3SigningContract();

private:
    static QString clientRoot();
    static QString scriptPath();
    static QByteArray readScript();
    static int runScript(const QString &clientRootPath, QByteArray *combinedOut);
};

QString TstBuildAndroid::clientRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

QString TstBuildAndroid::scriptPath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("app/tools/build-android.ps1"));
}

QByteArray TstBuildAndroid::readScript()
{
    return expandJoinedScripts(scriptPath(), 0);
}

int TstBuildAndroid::runScript(const QString &clientRootPath, QByteArray *combinedOut)
{
    QProcess proc;
    proc.setProgram(QStringLiteral("powershell.exe"));
    proc.setArguments({
        QStringLiteral("-NoProfile"),
        QStringLiteral("-ExecutionPolicy"),
        QStringLiteral("Bypass"),
        QStringLiteral("-File"),
        scriptPath(),
        QStringLiteral("-ClientRoot"),
        clientRootPath,
    });
    proc.start();
    if (!proc.waitForFinished(60000)) {
        proc.kill();
        proc.waitForFinished(5000);
        if (combinedOut)
            *combinedOut = proc.readAllStandardOutput() + proc.readAllStandardError()
                + QByteArray("timed out");
        return -1;
    }
    if (combinedOut)
        *combinedOut = proc.readAllStandardOutput() + proc.readAllStandardError();
    if (proc.exitStatus() != QProcess::NormalExit)
        return -1;
    return proc.exitCode();
}

void TstBuildAndroid::scriptExists()
{
    QVERIFY(QFileInfo(scriptPath()).isFile());
}

void TstBuildAndroid::scriptReadsPinWithOneRegex()
{
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");
    QVERIFY(text.contains("TP_ONNXRUNTIME_VERSION"));
    QVERIFY(text.contains("set\\(TP_ONNXRUNTIME_VERSION"));
}

void TstBuildAndroid::scriptContainsNoVersionLiteral()
{
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");
    QVERIFY(!text.contains("1.20.1"));
}

void TstBuildAndroid::scriptPassesGradleProperty()
{
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");
    QVERIFY(text.contains("-PtpOnnxRuntimeVersion"));
}

void TstBuildAndroid::scriptNeverInvokesAdb()
{
    // Stage 1 never invokes adb. Stage 2 may, after TP_ANDROID_SERIAL.
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");
    int split = text.indexOf("TP_ANDROID_SERIAL");
    if (split < 0)
        split = text.size();
    const QByteArray stage1 = text.left(split);
    QVERIFY(!stage1.contains("adb.exe"));
    QVERIFY(!stage1.contains(" adb "));
    QVERIFY(!stage1.contains("\nadb "));
    QVERIFY(!stage1.contains("--install"));
    QVERIFY(!stage1.contains("--reinstall"));
    QVERIFY(!stage1.contains("--device"));
}

void TstBuildAndroid::scriptRunsStage1Steps()
{
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");
    QVERIFY(text.contains("androiddeployqt"));
    QVERIFY(text.contains("cmake"));
    QVERIFY(text.contains("ZipFile") || text.contains("System.IO.Compression"));
    QVERIFY(text.contains("libonnxruntime.so"));
    QVERIFY(text.contains("yunet.onnx"));
    QVERIFY(text.contains("sface.onnx"));
    QVERIFY(text.contains("ocec.onnx"));
    QVERIFY(text.contains("PASS  stage 1"));
}

void TstBuildAndroid::scriptFindsDeploymentSettingsRecursively()
{
    // Qt writes android-TripPlannerApp-deployment-settings.json under the
    // app/ subdirectory of the Ninja tree, not at $BuildDir itself. A
    // non-recursive Get-ChildItem on the root reports the file missing
    // after a green cmake build.
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");

    const QByteArray needle = QByteArrayLiteral("android-*-deployment-settings.json");
    const int json = text.indexOf(needle);
    QVERIFY2(json >= 0, "deployment-settings json search is missing");

    const int start = text.lastIndexOf("Get-ChildItem", json);
    QVERIFY2(start >= 0, "Get-ChildItem for deployment-settings json is missing");

    int end = json + needle.size();
    int lines = 0;
    while (end < text.size() && lines < 8) {
        if (text.at(end) == '\n')
            ++lines;
        ++end;
    }
    const QByteArray window = text.mid(start, end - start);
    const bool recurse = window.contains("-Recurse");
    const bool underApp = window.contains("$BuildDir\\app")
        || window.contains("$BuildDir/app")
        || window.contains("Join-Path $BuildDir \"app\"");
    QVERIFY2(recurse || underApp, window.constData());

    const int failAt = text.indexOf("android deployment settings json missing");
    QVERIFY2(failAt >= 0, "missing-json fail is gone");
    QVERIFY2(failAt > start, "missing-json fail precedes the search");
    const QByteArray pick = text.mid(start, failAt - start);
    QVERIFY2(pick.contains("TripPlannerApp"), pick.constData());
}

void TstBuildAndroid::scriptDerivesAndroidBuildFromJsonDir()
{
    // CMake copies libTripPlannerApp_*.so into
    // $BuildDir/app/android-build/libs/<abi>/. --output $BuildDir/android-build
    // is a second tree that never received the .so, so androiddeployqt exits 2:
    // Cannot find application binary in .../android-build//libs/...
    // Output is the android-build next to the deployment-settings json.
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");

    const int jsonFail = text.indexOf("android deployment settings json missing");
    QVERIFY2(jsonFail >= 0, "missing-json fail is gone");
    const int outputAt = text.indexOf("--output", jsonFail);
    QVERIFY2(outputAt >= 0, "--output after json lookup is missing");

    const QByteArray window = text.mid(jsonFail, outputAt - jsonFail);
    QVERIFY2(window.contains("DirectoryName"), window.constData());

    const QByteArray hard = QByteArrayLiteral("Join-Path $BuildDir \"android-build\"");
    QVERIFY2(!window.contains(hard), window.constData());
}

void TstBuildAndroid::scriptPageAlignsStoredNativeLibraries()
{
    // A compressed .so cannot be mapped out of the APK. The 0.6.31 package
    // shipped 97 deflated libraries (144 MiB uncompressed) and the phone
    // spent the open extracting and relocating them. zipalign must keep the
    // 16 KiB page alignment those libraries were linked with.
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");
    QVERIFY(text.contains("native libraries are compressed"));
    QVERIFY(text.contains("zipalign -f -P 16"));
    QVERIFY(text.contains("Qt6QuickControls2Basic_arm64-v8a"));
    QVERIFY(text.contains("Qt6Test_arm64-v8a"));
}

void TstBuildAndroid::scriptSearchesUtf16InAppLibrary()
{
    // Qt rcc stores qrc aliases as UTF-16 in libTripPlannerApp. The scan
    // lives in publish-stage.ps1 and this script calls it on the app .so.
    const QByteArray text = readScript();
    QVERIFY2(!text.isEmpty(), "build-android.ps1 is missing");
    QVERIFY(text.contains("publish-stage.ps1"));
    QVERIFY(text.contains("Find-StreamNeedles"));
    QVERIFY(text.contains("utf16le"));
    QVERIFY(text.contains("utf16be"));
    QVERIFY(text.contains("libTripPlannerApp"));
}

void TstBuildAndroid::failClosedOnMissingPin()
{
    QVERIFY2(QFileInfo(scriptPath()).isFile(), "build-android.ps1 is missing");

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QFile cmake(QDir(tmp.path()).filePath(QStringLiteral("CMakeLists.txt")));
    QVERIFY(cmake.open(QIODevice::WriteOnly | QIODevice::Truncate));
    cmake.write("project(NoPin)\n");
    cmake.close();

    QByteArray out;
    const int code = runScript(tmp.path(), &out);
    QVERIFY2(code != 0, out.constData());
}

void TstBuildAndroid::failClosedOnEmptyPin()
{
    QVERIFY2(QFileInfo(scriptPath()).isFile(), "build-android.ps1 is missing");

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QFile cmake(QDir(tmp.path()).filePath(QStringLiteral("CMakeLists.txt")));
    QVERIFY(cmake.open(QIODevice::WriteOnly | QIODevice::Truncate));
    cmake.write("set(TP_ONNXRUNTIME_VERSION \"\")\n");
    cmake.close();

    QByteArray out;
    const int code = runScript(tmp.path(), &out);
    QVERIFY2(code != 0, out.constData());
}


void TstBuildAndroid::releaseKeystoreAndV2V3SigningContract()
{
    const QByteArray text = readScript();
    QVERIFY(text.contains("TP_RELEASE_KEYSTORE_PATH"));
    QVERIFY(text.contains("TP_RELEASE_KEYSTORE_PASSWORD"));
    QVERIFY(text.contains("TP_RELEASE_KEY_ALIAS"));
    QVERIFY(text.contains("--v2-signing-enabled"));
    QVERIFY(text.contains("--v3-signing-enabled"));

    QFile winPkg(QDir(clientRoot()).filePath(QStringLiteral("app/tools/package-windows.ps1")));
    QVERIFY(winPkg.open(QIODevice::ReadOnly));
    const QByteArray winBytes = winPkg.readAll();
    QVERIFY(winBytes.contains("windeployqt.exe"));
    QVERIFY(winBytes.contains("windows-x64.zip"));
}

QTEST_MAIN(TstBuildAndroid)
#include "tst_build_android.moc"
