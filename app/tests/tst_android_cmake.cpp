// Android CMake: if(ANDROID) beside if(WIN32), package source, ABI, deploy.
// Source-tree files, not qrc.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>

class TstAndroidCmake : public QObject
{
    Q_OBJECT

private slots:
    void cmakeListsExists();
    void aCommentCannotMoveTheAndroidBlock();
    void cmakeHasAndroidBlockBesideWin32();
    void cmakeSetsPackageSourceDir();
    void cmakeSetsAbiArm64V8aOnly();
    void cmakeSetsDeploymentSettings();
    void androidBlockOmitsOnnxAndVersionLiteral();
    void androidConfigureSucceeds();

private:
    static QString clientRoot();
    static QString cmakeListsPath();
    static QByteArray readCmake();
    static QByteArray codeOnly(const QByteArray &text);
    static QByteArray androidBlock(const QByteArray &text);
};

QString TstAndroidCmake::clientRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

QString TstAndroidCmake::cmakeListsPath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("app/CMakeLists.txt"));
}

QByteArray TstAndroidCmake::readCmake()
{
    QFile f(cmakeListsPath());
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return codeOnly(f.readAll());
}

/// Every line CMake would act on, with the comments removed.
///
/// The five assertions below locate the deployment block by searching for its
/// condition as plain text, and take the first hit in the file. That made a
/// COMMENT mentioning the condition enough to move all five onto some other
/// stretch of the file - which is how a paragraph explaining ONNX Runtime
/// discovery, added a hundred lines above, turned "the Android block sets
/// QT_ANDROID_PACKAGE_NAME" into a failure about a model runtime. The
/// searches now read code, so a comment can say anything it likes.
QByteArray TstAndroidCmake::codeOnly(const QByteArray &text)
{
    QByteArray out;
    out.reserve(text.size());
    const QList<QByteArray> lines = text.split('\n');
    for (const QByteArray &line : lines) {
        // Blank rather than dropped, so a line number in a failure message
        // still points at the right place in the file on disk.
        out += line.trimmed().startsWith('#') ? QByteArray() : line;
        out += '\n';
    }
    return out;
}

QByteArray TstAndroidCmake::androidBlock(const QByteArray &text)
{
    const int start = text.indexOf("if(ANDROID)");
    if (start < 0)
        return {};
    const int end = text.indexOf("endif()", start);
    if (end < 0)
        return {};
    return text.mid(start, end - start);
}

void TstAndroidCmake::aCommentCannotMoveTheAndroidBlock()
{
    // The trap, written down. Before codeOnly() existed this passed the
    // comment back as the block and every assertion after it described the
    // wrong thing.
    const QByteArray withComment = QByteArrayLiteral(
        "# a note about if(ANDROID) and if(WIN32)\n"
        "if(WIN32)\n"
        "    set(X 1)\n"
        "endif()\n"
        "if(ANDROID)\n"
        "    set(QT_ANDROID_PACKAGE_NAME \"com.kelbyvp.tripplanner\")\n"
        "endif()\n");
    const QByteArray code = codeOnly(withComment);
    QVERIFY(!code.contains("a note about"));
    QVERIFY(androidBlock(code).contains("QT_ANDROID_PACKAGE_NAME"));
    QVERIFY(code.indexOf("if(ANDROID)") > code.indexOf("if(WIN32)"));
    // And the real file's block is the deployment one, named rather than
    // assumed: five assertions keyed on position deserve one that says what
    // they think they found.
    QVERIFY(androidBlock(readCmake()).contains("QT_ANDROID_PACKAGE_NAME"));
}

void TstAndroidCmake::cmakeListsExists()
{
    QVERIFY(QFileInfo(cmakeListsPath()).isFile());
}

void TstAndroidCmake::cmakeHasAndroidBlockBesideWin32()
{
    const QByteArray text = readCmake();
    const int win32 = text.indexOf("if(WIN32)");
    QVERIFY2(win32 >= 0, "if(WIN32) is missing");
    const int android = text.indexOf("if(ANDROID)");
    QVERIFY2(android >= 0, "if(ANDROID) is missing");
    QVERIFY2(android > win32, "if(ANDROID) must sit beside if(WIN32)");
    const int endif = text.indexOf("endif()", win32);
    QVERIFY(endif >= 0);
    QVERIFY(android > endif);
    const QByteArray between = text.mid(endif + 7, android - (endif + 7));
    const QList<QByteArray> lines = between.split('\n');
    for (QByteArray line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        QVERIFY2(false, "if(ANDROID) must sit beside the if(WIN32) block");
    }
}

void TstAndroidCmake::cmakeSetsPackageSourceDir()
{
    const QByteArray block = androidBlock(readCmake());
    QVERIFY2(!block.isEmpty(), "if(ANDROID) is missing");
    QVERIFY(block.contains("QT_ANDROID_PACKAGE_SOURCE_DIR"));
    QVERIFY(block.contains("CMAKE_CURRENT_SOURCE_DIR"));
    QVERIFY(block.contains("/android"));
}

void TstAndroidCmake::cmakeSetsAbiArm64V8aOnly()
{
    const QByteArray block = androidBlock(readCmake());
    QVERIFY2(!block.isEmpty(), "if(ANDROID) is missing");
    QVERIFY(block.contains("QT_ANDROID_ABIS"));
    QVERIFY(block.contains("arm64-v8a"));
    QVERIFY(!block.contains("armeabi-v7a"));
    QVERIFY(!block.contains("x86_64"));
}

void TstAndroidCmake::cmakeSetsDeploymentSettings()
{
    const QByteArray block = androidBlock(readCmake());
    QVERIFY2(!block.isEmpty(), "if(ANDROID) is missing");
    QVERIFY(block.contains("QT_ANDROID_PACKAGE_NAME"));
    QVERIFY(block.contains("com.kelbyvp.tripplanner"));
    QVERIFY(block.contains("QT_ANDROID_MIN_SDK_VERSION"));
    QVERIFY(block.contains("33"));
    QVERIFY(block.contains("QT_ANDROID_TARGET_SDK_VERSION"));
    QVERIFY(block.contains("35"));
    QVERIFY(block.contains("QT_ANDROID_VERSION_NAME"));
    QVERIFY(block.contains("${PROJECT_VERSION}"));
    QVERIFY(block.contains("QT_ANDROID_VERSION_CODE"));
    QVERIFY(block.contains("${TP_VERSION_CODE}"));
}

void TstAndroidCmake::androidBlockOmitsOnnxAndVersionLiteral()
{
    const QByteArray block = androidBlock(readCmake());
    QVERIFY2(!block.isEmpty(), "if(ANDROID) is missing");
    QVERIFY(!block.contains("1.21.0"));
    QVERIFY(!block.contains("ONNX"));
    QVERIFY(!block.contains("onnx"));
}

void TstAndroidCmake::androidConfigureSucceeds()
{
    const QString qtAndroid = QStringLiteral("C:/Qt/6.11.1/android_arm64_v8a");
    const QString toolchain =
        QStringLiteral("C:/Qt/6.11.1/android_arm64_v8a/lib/cmake/Qt6/qt.toolchain.cmake");
    const QString hostQt = QStringLiteral("C:/Qt/6.11.1/msvc2022_64");
    const QString sdk = QDir::fromNativeSeparators(
        QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath(QStringLiteral("Android/Sdk")));
    const QString ndk = QDir(sdk).filePath(QStringLiteral("ndk/28.2.13676358"));
    const QString cmake = QStringLiteral("C:/Program Files/CMake/bin/cmake.exe");
    const QString ninja = QStringLiteral("C:/Qt/Tools/Ninja/ninja.exe");
    const QString javaHome =
        QStringLiteral("C:/Program Files/Eclipse Adoptium/jdk-17.0.17.10-hotspot");

    if (!QFileInfo(qtAndroid).isDir() || !QFileInfo(toolchain).isFile()
        || !QFileInfo(ndk).isDir() || !QFileInfo(sdk).isDir()
        || !QFileInfo(cmake).isFile() || !QFileInfo(ninja).isFile()) {
        QSKIP("Android kit or NDK is not installed");
    }

    QVERIFY2(QFileInfo(cmakeListsPath()).isFile(), "app CMakeLists.txt is missing");
    QVERIFY2(readCmake().contains("if(ANDROID)"), "if(ANDROID) is missing");

    const QRegularExpression pinRe(
        QStringLiteral("set\\(TP_ONNXRUNTIME_VERSION\\s+\"([^\"]+)\""));
    const QRegularExpressionMatch pinMatch =
        pinRe.match(QString::fromUtf8(readCmake()));
    const QString pin = pinMatch.hasMatch() ? pinMatch.captured(1) : QString();

    QString ortInclude;
    const QString ortCache = QDir::fromNativeSeparators(
        QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath(QStringLiteral("TripPlanner/ort-cache")));
    QDirIterator cacheIt(ortCache, {QStringLiteral("onnxruntime_cxx_api.h")},
                         QDir::Files, QDirIterator::Subdirectories);
    if (cacheIt.hasNext())
        ortInclude = QFileInfo(cacheIt.next()).absolutePath();

    bool pinnedAar = false;
    if (!pin.isEmpty()) {
        const QString gradleOrt = QDir::fromNativeSeparators(
            QDir(qEnvironmentVariable("USERPROFILE"))
                .filePath(QStringLiteral(
                    ".gradle/caches/modules-2/files-2.1/com.microsoft.onnxruntime/onnxruntime-android")));
        QDirIterator aarIt(gradleOrt, {QStringLiteral("*.aar")}, QDir::Files,
                           QDirIterator::Subdirectories);
        while (aarIt.hasNext()) {
            if (aarIt.next().contains(pin)) {
                pinnedAar = true;
                break;
            }
        }
    }
    if (ortInclude.isEmpty() && !pinnedAar)
        QSKIP("ORT headers are not in ort-cache or the pinned gradle AAR");

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString buildDir = tmp.path();

    QProcess proc;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("ANDROID_SDK_ROOT"), QDir::toNativeSeparators(sdk));
    env.insert(QStringLiteral("ANDROID_NDK_ROOT"), QDir::toNativeSeparators(ndk));
    if (QFileInfo(javaHome).isDir())
        env.insert(QStringLiteral("JAVA_HOME"), javaHome);
    proc.setProcessEnvironment(env);
    proc.setProgram(cmake);
    QStringList cmakeArgs = {
        QStringLiteral("-S"),
        clientRoot(),
        QStringLiteral("-B"),
        buildDir,
        QStringLiteral("-G"),
        QStringLiteral("Ninja"),
        QStringLiteral("-DCMAKE_TOOLCHAIN_FILE=") + toolchain,
        QStringLiteral("-DQT_HOST_PATH=") + hostQt,
        QStringLiteral("-DCMAKE_BUILD_TYPE=Release"),
        QStringLiteral("-DTP_BUILD_TESTS=OFF"),
        QStringLiteral("-DANDROID_SDK_ROOT=") + sdk,
        QStringLiteral("-DANDROID_NDK_ROOT=") + ndk,
        QStringLiteral("-DCMAKE_MAKE_PROGRAM=") + ninja,
    };
    if (!ortInclude.isEmpty())
        cmakeArgs.append(QStringLiteral("-DTP_ORT_INCLUDE=") + ortInclude);
    proc.setArguments(cmakeArgs);
    proc.start();
    QVERIFY2(proc.waitForFinished(180000), "Android cmake configure timed out");
    const QByteArray out = proc.readAllStandardOutput() + proc.readAllStandardError();
    QVERIFY2(proc.exitStatus() == QProcess::NormalExit, out.constData());
    QVERIFY2(proc.exitCode() == 0, out.constData());
}

QTEST_MAIN(TstAndroidCmake)
#include "tst_android_cmake.moc"
