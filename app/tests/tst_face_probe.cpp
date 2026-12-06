// Phase P.4 / P.5: device-only face probe is linked for Android, and
// verify-ui.ps1 exempts that exact source file. Source-tree files, not qrc.
#include "ExpandJoinedScripts.h"
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

class TstFaceProbe : public QObject
{
    Q_OBJECT

private slots:
    void probeSourceExists();
    void cmakeLinksProbeOnlyOnAndroidApp();
    void probeNotInTpSources();
    void probeMentionsRequiredTokens();
    void probeUsesProductionDetectors();
    void probeHasNoNetworkLiterals();
    void probeHasNoVersionLiteral();
    void buildAndroidHasStage2Half();
    void stage2AnchorsFaceAndDimCounts();
    void cmakeRejectsUnmatchedAar();
    void cmakeFatalNamesPin();
    void cmakeAcceptsOrtInclude();
    void cmakeCommentOmitsStepHistory();
    void buildAndroidEnsuresHeadersBeforeConfigure();
    void stage1PathDoesNotInvokeAdb();
    void stage2SignsWithApksignerBeforeInstall();
    void stage2DoesNotInstallUnsigned();
    void stage2StartsAdbServerBeforeGetprop();
    void stage2FiltersDaemonBannerFromAbi();
    void scriptIsAscii();
    void verifyUiExemptsExactProbeFile();
    void exemptionIsNotAWildcard();
    void exemptionCommentNamesTheFile();
    void heavyBackendsWaitForTheShownWindow();

private:
    static QString clientRoot();
    static QString probePath();
    static QString cmakeListsPath();
    static QString scriptPath();
    static QString verifyUiPath();
    static QByteArray readFile(const QString &path);
    static QByteArray allAndroidBlocks(const QByteArray &cmake);
    static QByteArray tpSourcesBlock(const QByteArray &cmake);
    static QByteArray stage1Half(const QByteArray &script);
    static QByteArray stage2Half(const QByteArray &script);
};

QString TstFaceProbe::clientRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

QString TstFaceProbe::probePath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("app/FaceProbe.cpp"));
}

QString TstFaceProbe::cmakeListsPath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("app/CMakeLists.txt"));
}

QString TstFaceProbe::scriptPath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("app/tools/build-android.ps1"));
}

QString TstFaceProbe::verifyUiPath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("tools/coverage.ps1"));
}

QByteArray TstFaceProbe::readFile(const QString &path)
{
    if (path.endsWith(QStringLiteral("build-android.ps1")))
        return expandJoinedScripts(path, 0);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

QByteArray TstFaceProbe::allAndroidBlocks(const QByteArray &cmake)
{
    QByteArray out;
    int pos = 0;
    while (true) {
        const int start = cmake.indexOf("if(ANDROID)", pos);
        if (start < 0)
            break;
        const int end = cmake.indexOf("endif()", start);
        if (end < 0)
            break;
        out += cmake.mid(start, end - start);
        pos = end + 7;
    }
    return out;
}

QByteArray TstFaceProbe::tpSourcesBlock(const QByteArray &cmake)
{
    const int start = cmake.indexOf("set(TP_SOURCES");
    if (start < 0)
        return {};
    const int end = cmake.indexOf(')', start);
    if (end < 0)
        return {};
    return cmake.mid(start, end - start);
}

QByteArray TstFaceProbe::stage1Half(const QByteArray &script)
{
    int split = script.indexOf("TP_ANDROID_SERIAL");
    if (split < 0)
        split = script.size();
    return script.left(split);
}

QByteArray TstFaceProbe::stage2Half(const QByteArray &script)
{
    const int split = script.indexOf("TP_ANDROID_SERIAL");
    if (split < 0)
        return {};
    return script.mid(split);
}

void TstFaceProbe::probeSourceExists()
{
    QVERIFY2(QFileInfo(probePath()).isFile(),
             "FaceProbe.cpp is missing under app/");
}

void TstFaceProbe::cmakeLinksProbeOnlyOnAndroidApp()
{
    const QByteArray cmake = readFile(cmakeListsPath());
    QVERIFY2(!cmake.isEmpty(), "client/CMakeLists.txt is missing");
    QVERIFY2(cmake.contains("FaceProbe.cpp"),
             "CMakeLists.txt does not name FaceProbe.cpp");

    const QByteArray android = allAndroidBlocks(cmake);
    QVERIFY2(android.contains("FaceProbe.cpp"),
             "FaceProbe.cpp is not added inside if(ANDROID)");
    QVERIFY2(android.contains("target_sources"),
             "if(ANDROID) does not call target_sources for the probe");
    QVERIFY2(android.contains("TripPlannerApp"),
             "probe is not added on TripPlannerApp");

    // Every FaceProbe.cpp mention must sit inside an if(ANDROID) block.
    int pos = 0;
    while (true) {
        const int hit = cmake.indexOf("FaceProbe.cpp", pos);
        if (hit < 0)
            break;
        const int blockStart = cmake.lastIndexOf("if(ANDROID)", hit);
        const int blockEnd = cmake.indexOf("endif()", blockStart);
        QVERIFY2(blockStart >= 0 && blockEnd > hit,
                 "FaceProbe.cpp appears outside if(ANDROID)");
        pos = hit + 13;
    }
}

void TstFaceProbe::probeNotInTpSources()
{
    const QByteArray cmake = readFile(cmakeListsPath());
    QVERIFY2(!cmake.isEmpty(), "client/CMakeLists.txt is missing");
    const QByteArray sources = tpSourcesBlock(cmake);
    QVERIFY2(!sources.isEmpty(), "set(TP_SOURCES) is missing");
    QVERIFY2(!sources.contains("FaceProbe.cpp"),
             "FaceProbe.cpp must not join TP_SOURCES");
}

void TstFaceProbe::probeMentionsRequiredTokens()
{
    const QByteArray src = readFile(probePath());
    QVERIFY2(!src.isEmpty(), "FaceProbe.cpp is missing");
    const QByteArray lower = src.toLower();
    QVERIFY2(lower.contains("yunet"), "probe does not load YuNet");
    QVERIFY2(lower.contains("sface"), "probe does not load SFace");
    QVERIFY2(src.contains("YunetDetector"), "probe does not use YunetDetector");
    QVERIFY2(src.contains("SfaceEmbedder"), "probe does not use SfaceEmbedder");
    QVERIFY2(src.contains("faces/FaceModelSpec.h"), "probe does not use FaceModelSpec");
    QVERIFY2(!lower.contains("ocec"), "probe still loads OCEC");
    QVERIFY2(lower.contains("probe_face.jpg"), "probe does not read probe_face.jpg");
    QVERIFY2(lower.contains("sface dim"), "probe does not print sface dim");
    QVERIFY2(lower.contains("yunet faces"), "probe does not print yunet faces");
    QVERIFY2(lower.contains("qt loaded"), "probe does not print qt loaded");
    QVERIFY2(lower.contains("onnxruntime"), "probe does not print onnxruntime");
    const bool failClosed = lower.contains("qfatal")
        || lower.contains("fail closed")
        || src.contains("abort(")
        || src.contains("std::abort");
    QVERIFY2(failClosed, "probe does not fail closed");
}

void TstFaceProbe::probeUsesProductionDetectors()
{
    const QByteArray src = readFile(probePath());
    QVERIFY2(!src.isEmpty(), "FaceProbe.cpp is missing");
    QVERIFY2(!src.toLower().contains("ocec"), "probe still names OCEC");
    QVERIFY2(!src.contains(".Run("), "probe still runs its own session");
    QVERIFY2(!src.contains("decodeYunet"), "probe still owns a YuNet decode");
    QVERIFY2(src.contains("YunetDetector"), "probe does not call YunetDetector");
    QVERIFY2(src.contains("SfaceEmbedder"), "probe does not call SfaceEmbedder");
}

void TstFaceProbe::probeHasNoNetworkLiterals()
{
    const QByteArray src = readFile(probePath());
    QVERIFY2(!src.isEmpty(), "FaceProbe.cpp is missing");
    QVERIFY(!src.contains("https://"));
    QVERIFY(!src.contains("http://"));
    QVERIFY(!src.contains("QNetwork"));
    QVERIFY(!src.contains("PocketBase"));
    QVERIFY(!src.contains(":8091"));
}

void TstFaceProbe::probeHasNoVersionLiteral()
{
    const QByteArray src = readFile(probePath());
    QVERIFY2(!src.isEmpty(), "FaceProbe.cpp is missing");
    QVERIFY(!src.contains("1.21.0"));
    QVERIFY(!src.contains("1.20.1"));
}

void TstFaceProbe::buildAndroidHasStage2Half()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    QVERIFY2(script.contains("TP_ANDROID_SERIAL"),
             "stage 2 does not read TP_ANDROID_SERIAL");
    QVERIFY2(script.contains("PASS  stage 2"),
             "stage 2 does not print the PASS line");
    QVERIFY2(script.contains("qt loaded"),
             "stage 2 PASS line omits qt loaded");
    QVERIFY2(script.contains("yunet faces"),
             "stage 2 PASS line omits yunet faces");
    QVERIFY2(script.contains("sface dim 128"),
             "stage 2 PASS line omits sface dim 128");
    QVERIFY2(script.contains("PARTIAL"),
             "stage 2 omits the emulator PARTIAL line");
    QVERIFY2(!script.contains("1.21.0"),
             "build-android.ps1 must not write a version literal");
    QVERIFY2(!script.contains("1.20.1"),
             "build-android.ps1 must not write a version literal");
}

void TstFaceProbe::stage2AnchorsFaceAndDimCounts()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    QVERIFY2(script.contains("yunet faces 1(?!\\d)"),
             "stage 2 must reject yunet faces 10 as a match for 1");
    QVERIFY2(script.contains("sface dim 128(?!\\d)"),
             "stage 2 must reject sface dim 1280 as a match for 128");
}

void TstFaceProbe::cmakeRejectsUnmatchedAar()
{
    const QByteArray cmake = readFile(cmakeListsPath());
    QVERIFY2(!cmake.isEmpty(), "client/CMakeLists.txt is missing");
    QVERIFY2(!cmake.contains("NOT _tp_aar AND _tp_aars"),
             "CMake must not pick an AAR that does not match the pin");
    QVERIFY2(!cmake.contains("list(GET _tp_aars 0"),
             "CMake must not fall back to the first AAR");
}

void TstFaceProbe::cmakeFatalNamesPin()
{
    const QByteArray cmake = readFile(
        QDir(clientRoot()).filePath(QStringLiteral("app/cmake/TpOnnxRuntime.cmake")));
    QVERIFY2(!cmake.isEmpty(), "app/cmake/TpOnnxRuntime.cmake is missing");
    bool named = false;
    for (QByteArray line : cmake.split('\n')) {
        if (line.contains("FATAL_ERROR") && line.contains("TP_ONNXRUNTIME_VERSION"))
            named = true;
    }
    QVERIFY2(named, "header FATAL_ERROR must name the pin");
}

void TstFaceProbe::cmakeAcceptsOrtInclude()
{
    const QByteArray cmake = readFile(
        QDir(clientRoot()).filePath(QStringLiteral("app/cmake/TpOnnxRuntime.cmake")));
    QVERIFY2(!cmake.isEmpty(), "app/cmake/TpOnnxRuntime.cmake is missing");
    QVERIFY2(cmake.contains("TP_ORT_INCLUDE"),
             "CMake must accept an include path from the build script");
}

void TstFaceProbe::cmakeCommentOmitsStepHistory()
{
    const QByteArray cmake = readFile(cmakeListsPath());
    QVERIFY2(!cmake.isEmpty(), "client/CMakeLists.txt is missing");
    QVERIFY2(!cmake.contains("P.0"),
             "probe comment must not cite step P.0");
}

void TstFaceProbe::buildAndroidEnsuresHeadersBeforeConfigure()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    const int ensureAt = script.indexOf("onnxruntime_cxx_api.h");
    QVERIFY2(ensureAt >= 0, "script does not resolve ORT headers");
    const int cmakeAt = script.indexOf("cmake configure");
    QVERIFY2(cmakeAt >= 0, "cmake configure step is missing");
    QVERIFY2(ensureAt < cmakeAt, "headers must exist before cmake configure");
    QVERIFY2(script.contains("TP_ORT_INCLUDE"),
             "script must pass the resolved include path");
}

void TstFaceProbe::stage1PathDoesNotInvokeAdb()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    QVERIFY2(script.contains("TP_ANDROID_SERIAL"),
             "stage-2 half is missing");
    const QByteArray stage1 = stage1Half(script);
    QVERIFY2(!stage1.contains("adb.exe"), "stage 1 names adb.exe");
    QVERIFY2(!stage1.contains(" adb "), "stage 1 invokes adb");
    QVERIFY2(!stage1.contains("\nadb "), "stage 1 invokes adb");
}

void TstFaceProbe::stage2SignsWithApksignerBeforeInstall()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    const QByteArray stage2 = stage2Half(script);
    QVERIFY2(!stage2.isEmpty(), "stage-2 half is missing");
    const int signAt = stage2.toLower().indexOf("apksigner");
    QVERIFY2(signAt >= 0, "stage 2 does not sign with apksigner");
    const int installAt = stage2.indexOf("install");
    QVERIFY2(installAt >= 0, "stage 2 does not install");
    QVERIFY2(signAt < installAt, "stage 2 must sign before adb install");
}

void TstFaceProbe::stage2DoesNotInstallUnsigned()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    const QByteArray stage2 = stage2Half(script);
    QVERIFY2(!stage2.isEmpty(), "stage-2 half is missing");

    bool sawInstall = false;
    const QList<QByteArray> lines = stage2.split('\n');
    for (QByteArray line : lines) {
        if (!line.contains("install"))
            continue;
        const QByteArray trimmed = line.trimmed();
        if (trimmed.startsWith('#'))
            continue;
        if (trimmed.contains("Write-Host") || trimmed.contains("Write-Fail"))
            continue;
        sawInstall = true;
        QVERIFY2(!line.contains("unsigned"),
                 "stage 2 installs a path containing unsigned");
        QVERIFY2(!line.contains("$pkg.FullName"),
                 "stage 2 installs the unsigned package variable");
    }
    QVERIFY2(sawInstall, "stage 2 has no install command");
}

void TstFaceProbe::stage2StartsAdbServerBeforeGetprop()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    const QByteArray stage2 = stage2Half(script);
    QVERIFY2(!stage2.isEmpty(), "stage-2 half is missing");
    const int startAt = stage2.indexOf("start-server");
    QVERIFY2(startAt >= 0, "stage 2 does not start the adb server");
    const int getpropAt = stage2.indexOf("getprop");
    QVERIFY2(getpropAt >= 0, "stage 2 does not read getprop");
    QVERIFY2(startAt < getpropAt, "stage 2 must start-server before getprop");
}

void TstFaceProbe::stage2FiltersDaemonBannerFromAbi()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    const QByteArray stage2 = stage2Half(script);
    QVERIFY2(!stage2.isEmpty(), "stage-2 half is missing");
    QVERIFY2(stage2.contains("arm64-v8a"), "ABI filter omits arm64-v8a");
    QVERIFY2(stage2.contains("x86_64"), "ABI filter omits x86_64");
    QVERIFY2(stage2.contains("\"x86\"") || stage2.contains("'x86'"),
             "ABI filter omits x86");
    QVERIFY2(stage2.contains("armeabi-v7a"), "ABI filter omits armeabi-v7a");
    QVERIFY2(stage2.contains("^\\d+$"),
             "API filter does not require digits");
}

void TstFaceProbe::scriptIsAscii()
{
    const QByteArray script = readFile(scriptPath());
    QVERIFY2(!script.isEmpty(), "build-android.ps1 is missing");
    for (int i = 0; i < script.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(script.at(i));
        QVERIFY2(c < 128, "build-android.ps1 is not ASCII");
    }
}

void TstFaceProbe::verifyUiExemptsExactProbeFile()
{
    QVERIFY2(QFileInfo(probePath()).isFile(),
             "FaceProbe.cpp is missing; exemption is untestable");
    const QByteArray text = readFile(verifyUiPath());
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY2(text.contains("FaceProbe.cpp"),
             "verify-ui.ps1 does not name FaceProbe.cpp");
    QVERIFY2(text.contains("-ieq \"FaceProbe.cpp\"")
                 || text.contains("-eq \"FaceProbe.cpp\""),
             "exemption is not an exact file name compare");
}

void TstFaceProbe::exemptionIsNotAWildcard()
{
    const QByteArray text = readFile(verifyUiPath());
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY2(!text.contains("Face*.cpp"), "exemption uses a Face* wildcard");
    QVERIFY2(!text.contains("*Probe*"), "exemption uses a *Probe* wildcard");
    QVERIFY2(!text.contains("FaceProbe*"), "exemption uses a FaceProbe* wildcard");
    QVERIFY2(!text.contains("*.cpp\")") || text.contains("-ieq \"main.cpp\""),
             "exemption must not skip every cpp by wildcard");
}

void TstFaceProbe::exemptionCommentNamesTheFile()
{
    const QByteArray text = readFile(verifyUiPath());
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY2(text.contains("FaceProbe.cpp"),
             "verify-ui.ps1 does not name FaceProbe.cpp");

    const QList<QByteArray> lines = text.split('\n');
    bool commentNamesFile = false;
    for (QByteArray line : lines) {
        line = line.trimmed();
        if (!line.startsWith('#'))
            continue;
        if (line.contains("FaceProbe.cpp")
            && (line.contains("device-only") || line.contains("arm64"))) {
            commentNamesFile = true;
            break;
        }
    }
    QVERIFY2(commentNamesFile,
             "exemption comment must name FaceProbe.cpp and the device-only arm64 reason");
}

void TstFaceProbe::heavyBackendsWaitForTheShownWindow()
{
    // 0.6.28 cold start. The ONNX face backend, the screening backend, the eye
    // backend, FaceIndex, and the library scanner sat on the start path in
    // main(); every ONNX model load ran ahead of the first frame. The window
    // must come up first, and the heavy construction must start off the GUI
    // thread after it. engine.load(url) is the point where the root window
    // exists, so every heavy constructor text must sit below it.
    const QByteArray main = readFile(
        QDir(clientRoot()).filePath(QStringLiteral("app/AppServices.cpp")));
    QVERIFY2(!main.isEmpty(), "app/main.cpp is missing");
    const int loadAt = main.indexOf("engine.load(url)");
    QVERIFY2(loadAt >= 0, "engine.load(url) is missing");
    struct Heavy {
        const char *ctor;
        const char *what;
    };
    const Heavy heavy[] = {
        {"make_unique<OnnxFaceBackend>", "the ONNX face backend"},
        {"make_unique<FaceIndex>", "FaceIndex"},
        {"make_unique<OcecEyeBackend>", "the eye backend"},
        {"make_unique<OnnxScreenBackend>", "the screening backend"},
        {"make_unique<AndroidLibraryScanner>", "the library scanner"},
    };
    for (const Heavy &item : heavy) {
        const int at = main.indexOf(item.ctor);
        QVERIFY2(at >= 0, item.what);
        const QString why = QStringLiteral("%1 must not be constructed before "
                                           "the window is shown")
                                .arg(QString::fromUtf8(item.what));
        QVERIFY2(at > loadAt, qUtf8Printable(why));
    }
    QVERIFY2(main.contains("QThreadPool::globalInstance()->start("),
             "the deferred backends must be constructed off the GUI thread");
    QVERIFY2(main.contains("QTimer::singleShot(0, &app"),
             "the deferred backends must start after the window is shown");
}

QTEST_MAIN(TstFaceProbe)
#include "tst_face_probe.moc"
