// Model assets and the ONNX Runtime pin. Source-tree files, not qrc.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QString>

class TstModels : public QObject
{
    Q_OBJECT

private slots:
    void modelsDirectoryExists();
    void threeModelsAndProbeImageExist();
    void eachAssetSha256Matches();
    void cmakeNamesEachOfTheFourFiles();
    void cmakePinsOnnxRuntimeVersion();
    void cmakeRecordsWinX64ZipSha256();

    // Brief 19 PR 2. The screening model is the first asset in this project
    // that is fetched rather than committed, so the things that would normally
    // be proved by its bytes sitting in git have to be proved here instead.
    void clipLicenceIsCommitted();
    void clipModelIsGitignored();
    void fetchScriptPinsTheClipModelAndRefusesOnMismatch();
    void fetchScriptRefusesAnUnsetPin();
    void promptsTableNamesTheSamePinTheFetchScriptUses();
    void promptsBuilderWritesNothingWithoutTheModel();
    void fixtureBuilderIsCommitted();
    void cmakeShipsThePromptsTable();
    void cmakeDefinesTheScreenModelOnlyWhenBothHalvesAgree();
    void cmakeCompilesTheScreenBackendOnlyIntoTheApp();
    void theScreenBackendDelegatesEveryDecisionToThePureHalf();
    void verifyUiSkipsTheScreenBackendByName();
    void theProductionRootInstallsTheRealBackend();
    // Review round 1.
    void theScreenBackendIsExecutedBySomething();
    void theProductionRootReportsWhyScreeningIsUnavailable();
    void cmakeSaysHowToGetTheScreenModelWhenItIsAbsent();
    void fetchScriptSaysToConfigureAgainAfterADownload();
    void fixtureBuilderRecordsTheCropItFedTheModel();

    // Sweep 1, lens 0. The Windows runtime, which the brief names as the one
    // thing standing between a desktop traveler and a live share control.
    void theWindowsRuntimePinHasAConsumer();
    void fetchScriptFetchesTheWindowsRuntimeUnderThatPin();
    void cmakeWiresTheWindowsRuntimeAndShipsItsLibrary();
    void cmakeDoesNotEmbedWeightsNothingCanRun();
    void aRuntimeBuildIsProvedByATestThatRunsTheModel();

private:
    static QString clientRoot();
    static QString modelsDir();
    static QString cmakeListsPath();
    static QString readText(const QString &relative);
};

QString TstModels::readText(const QString &relative)
{
    QFile file(QDir(clientRoot()).filePath(relative));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

QString TstModels::clientRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

QString TstModels::modelsDir()
{
    return QDir(clientRoot()).filePath(QStringLiteral("app/assets/models"));
}

QString TstModels::cmakeListsPath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("app/CMakeLists.txt"));
}

void TstModels::modelsDirectoryExists()
{
    QVERIFY(QFileInfo(modelsDir()).isDir());
}

void TstModels::threeModelsAndProbeImageExist()
{
    const QDir dir(modelsDir());
    QVERIFY(dir.exists(QStringLiteral("yunet.onnx")));
    QVERIFY(dir.exists(QStringLiteral("sface.onnx")));
    QVERIFY(dir.exists(QStringLiteral("ocec.onnx")));
    QVERIFY(dir.exists(QStringLiteral("probe_face.jpg")));
}

void TstModels::eachAssetSha256Matches()
{
    const struct {
        const char *name;
        const char *sha256;
    } assets[] = {
        {"yunet.onnx", "8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4"},
        {"sface.onnx", "0ba9fbfa01b5270c96627c4ef784da859931e02f04419c829e83484087c34e79"},
        {"ocec.onnx", "28fdb1b2782d837a998203d0264f076a00dc501f0bc2318315251a2915dd483c"},
        {"probe_face.jpg", "2df824812d492f7dc916fa006bd89ae2e2155f03723faeeb12efdf14983ee179"},
    };

    const QDir dir(modelsDir());
    for (const auto &asset : assets) {
        QFile f(dir.filePath(QString::fromLatin1(asset.name)));
        QVERIFY2(f.open(QIODevice::ReadOnly), asset.name);
        const QByteArray bytes = f.readAll();
        const QString actual = QString::fromLatin1(
            QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
        QCOMPARE(actual, QString::fromLatin1(asset.sha256));
    }
}

void TstModels::cmakeNamesEachOfTheFourFiles()
{
    QFile f(cmakeListsPath());
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(text.contains("assets/models/yunet.onnx"));
    QVERIFY(text.contains("assets/models/sface.onnx"));
    QVERIFY(text.contains("assets/models/ocec.onnx"));
    QVERIFY(text.contains("assets/models/probe_face.jpg"));
}

void TstModels::cmakePinsOnnxRuntimeVersion()
{
    QFile f(cmakeListsPath());
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(text.contains("set(TP_ONNXRUNTIME_VERSION \"1.21.0\")"));
}

void TstModels::cmakeRecordsWinX64ZipSha256()
{
    QFile f(cmakeListsPath());
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(text.contains(
        "set(TP_ONNXRUNTIME_WIN_X64_SHA256 \""
        "5c07bb2805cd666dda75fa9bfa60e75f2f90d478b952298dd9d55c00740d81bf"));
}

void TstModels::clipLicenceIsCommitted()
{
    // The model file is not in git, so its licence has to be, or a clean clone
    // carries no record of what it is about to download.
    const QString licence = readText(QStringLiteral("app/assets/models/LICENSE-clip"));
    QVERIFY(!licence.isEmpty());
    QVERIFY(licence.contains(QStringLiteral("MIT License")));
    QVERIFY(licence.contains(QStringLiteral("CLIP")));
    QVERIFY(licence.contains(QStringLiteral("fetch-models.ps1")));
}

void TstModels::clipModelIsGitignored()
{
    // 89 MB. It follows the ONNX Runtime archive's rule, not the three small
    // face models'. If this line ever disappears the next `git add -A` commits
    // the weights, and nothing else in the tree would notice.
    const QString ignore = readText(QStringLiteral(".gitignore"));
    QVERIFY(ignore.contains(QStringLiteral("app/assets/models/clip_vision_int8.onnx")));
}

void TstModels::fetchScriptPinsTheClipModelAndRefusesOnMismatch()
{
    const QString script = readText(QStringLiteral("app/tools/fetch-models.ps1"));
    QVERIFY(!script.isEmpty());
    QVERIFY(script.contains(QStringLiteral("clip_vision_int8.onnx")));
    // A 64-hex pin, and the refusal that makes it mean anything.
    QVERIFY(QRegularExpression(QStringLiteral("Sha\\s*=\\s*\"[0-9a-f]{64}\""))
                .match(script)
                .hasMatch());
    QVERIFY(script.contains(QStringLiteral("sha256 mismatch")));
    QVERIFY(script.contains(QStringLiteral("Nothing was written")));
    // The download lands on a .part and is hashed there, so a bad file can
    // never replace a good one at the real path.
    QVERIFY(script.contains(QStringLiteral("$path.part")));
}

void TstModels::fetchScriptRefusesAnUnsetPin()
{
    // The state the brief allows when no network was ever available: ship the
    // pin unset. An unset pin must refuse every write, not fetch unverified.
    // The check is inside Save-PinnedFile now, which is the one download body
    // both the weights and the runtime archive route through - so the refusal
    // this test names covers both rather than only the model row.
    const QString script = readText(QStringLiteral("app/tools/fetch-models.ps1"));
    QVERIFY(script.contains(QStringLiteral("IsNullOrWhiteSpace($sha)")));
    QVERIFY(script.contains(QStringLiteral("no pinned sha256")));
    QCOMPARE(script.count(QStringLiteral("Invoke-WebRequest")), 1);
}

void TstModels::promptsTableNamesTheSamePinTheFetchScriptUses()
{
    // The one pairing that matters. The table's arithmetic is only meaningful
    // against the weights it was built from, so these two strings agreeing is
    // what TP_HAS_SCREEN_MODEL is a check on.
    const QString table = readText(QStringLiteral("app/assets/models/screen_prompts.json"));
    QVERIFY(!table.isEmpty());
    const QRegularExpressionMatch inTable =
        QRegularExpression(QStringLiteral("\"model_sha256\"\\s*:\\s*\"([0-9a-f]{64})\""))
            .match(table);
    QVERIFY(inTable.hasMatch());

    const QString script = readText(QStringLiteral("app/tools/fetch-models.ps1"));
    const QRegularExpressionMatch inScript =
        QRegularExpression(QStringLiteral("Sha\\s*=\\s*\"([0-9a-f]{64})\""))
            .match(script);
    QVERIFY(inScript.hasMatch());
    QCOMPARE(inTable.captured(1), inScript.captured(1));
}

void TstModels::promptsBuilderWritesNothingWithoutTheModel()
{
    const QString builder = readText(QStringLiteral("app/tools/build-screen-prompts.py"));
    QVERIFY(!builder.isEmpty());
    QVERIFY(builder.contains(QStringLiteral("Nothing was written")));
    // The text encoder is a build dependency and never ships. If this ever
    // becomes a runtime download the app grows 64 MB and a tokenizer.
    QVERIFY(builder.contains(QStringLiteral("text_model_quantized.onnx")));
    QVERIFY(!readText(QStringLiteral("app/CMakeLists.txt"))
                 .contains(QStringLiteral("text_model")));
}

void TstModels::fixtureBuilderIsCommitted()
{
    // The recorded embeddings the client gate asserts against are only
    // believable if the run that produced them can be repeated.
    const QString builder = readText(QStringLiteral("app/tools/make-screen-fixtures.py"));
    QVERIFY(!builder.isEmpty());
    QVERIFY(builder.contains(QStringLiteral("screen_embeddings.json")));
    QVERIFY(builder.contains(QStringLiteral("passport_specimen.jpg")));
    QVERIFY(QFileInfo(QDir(clientRoot())
                          .filePath(QStringLiteral("client/fixtures/screening/passport_specimen.jpg")))
                .isFile());
    QVERIFY(QFileInfo(QDir(clientRoot())
                          .filePath(QStringLiteral("client/fixtures/screening/screen_embeddings.json")))
                .isFile());
}

void TstModels::cmakeShipsThePromptsTable()
{
    // The table is committed and always ships. The weights are conditional; the
    // table is not, because without it the backend has nothing to refuse with.
    const QString cmake = readText(QStringLiteral("app/cmake/TpOnnxRuntime.cmake"));
    QVERIFY(cmake.contains(QStringLiteral("assets/models/screen_prompts.json")));
}

void TstModels::cmakeDefinesTheScreenModelOnlyWhenBothHalvesAgree()
{
    const QString cmake = readText(QStringLiteral("app/cmake/TpOnnxRuntime.cmake"));
    QVERIFY(cmake.contains(QStringLiteral("TP_HAS_SCREEN_MODEL")));
    // Present is not enough: CMake hashes the file on disk and compares it to
    // the table's own model_sha256, so a stale download and a fresh table
    // cannot be paired by accident.
    QVERIFY(cmake.contains(QStringLiteral("file(SHA256")));
    QVERIFY(cmake.contains(QStringLiteral("model_sha256")));
}

void TstModels::cmakeCompilesTheScreenBackendOnlyIntoTheApp()
{
    // Same rule as the two ORT backends already in this tree: the app target
    // compiles them, Client must not, or TripPlannerClient acquires an ONNX
    // Runtime dependency and every ctest binary needs one.
    QVERIFY(readText(QStringLiteral("app/CMakeLists.txt"))
                .contains(QStringLiteral("TripPlannerOnnx")));
    QVERIFY(readText(QStringLiteral("client/vision-onnx/CMakeLists.txt"))
                .contains(QStringLiteral("OnnxScreenBackend.cpp")));
    QVERIFY(!readText(QStringLiteral("client/CMakeLists.txt"))
                 .contains(QStringLiteral("OnnxScreenBackend")));
}

void TstModels::theScreenBackendDelegatesEveryDecisionToThePureHalf()
{
    const QString backend = readText(QStringLiteral("client/vision-onnx/OnnxScreenBackend.cpp"));
    QVERIFY(!backend.isEmpty());
    // This file is coverage-skipped by name, so anything decided inside it is
    // decided where no test measures it. The table, the preprocessing and the
    // normalizing all live in files the client gate covers, and this one is
    // only allowed to call them.
    QVERIFY(backend.contains(QStringLiteral("ScreenPrompts")));
    QVERIFY(backend.contains(QStringLiteral("screenClipTensor")));
    QVERIFY(backend.contains(QStringLiteral("screenL2Normalize")));
    // Both halves, or ready() is false. Neither define alone is enough: ORT
    // with no weights has nothing to run, and weights with no ORT cannot be run.
    QVERIFY(backend.contains(QStringLiteral("defined(TP_HAS_ORT) && defined(TP_HAS_SCREEN_MODEL)")));
}

void TstModels::verifyUiSkipsTheScreenBackendByName()
{
    // Named in three places, as the two ORT backends already in this tree are:
    // the coverage exclusion, the comment that says why, and the
    // never-loaded-by-a-test sweep, which would otherwise fail the gate for a
    // file no ctest binary links. Comparing the count against OcecEyeBackend's
    // rather than pinning a literal is the assertion that actually holds: it
    // says this backend is treated exactly as the existing ones are, and it
    // survives someone adding a fourth mention to all of them.
    const QString gate = readText(QStringLiteral("tools/verify-ui.ps1"));
    QVERIFY(!gate.isEmpty());
    const int existing = gate.count(QStringLiteral("OcecEyeBackend.cpp"));
    QVERIFY(existing >= 2);
    QCOMPARE(gate.count(QStringLiteral("OnnxScreenBackend.cpp")), existing);
    QCOMPARE(gate.count(QStringLiteral("OnnxFaceBackend.cpp")), existing);
}

void TstModels::theProductionRootInstallsTheRealBackend()
{
    // A backend nothing constructs is dead code, and dead code that compiles
    // reads exactly like working code. The production root must build the ONNX
    // backend, not the null one.
    //
    // Swapping them changes nothing on a clean clone, which is the point:
    // OnnxScreenBackend with no runtime and no weights reports ready() == false
    // and CannotClassify for every still, the same two answers
    // NullScreenBackend gives. What it adds is that a build WITH both starts
    // screening, with no further edit to main.cpp.
    const QString root = readText(QStringLiteral("app/AppServices.cpp"));
    QVERIFY(!root.isEmpty());
    QVERIFY(root.contains(QStringLiteral("static OnnxScreenBackend screenBackend;")));
    // Not "no `static NullScreenBackend`" - a plain string with no escape hatch
    // is the stronger gate, and it is why the comment above that line in
    // main.cpp says "the null backend" rather than naming the class.
    QVERIFY(!root.contains(QStringLiteral("NullScreenBackend")));
}

void TstModels::theScreenBackendIsExecutedBySomething()
{
    // Review round 1's finding. For one commit this backend was compiled into
    // TripPlannerApp alone and constructed by one line of main.cpp, so no test
    // ran a statement of it: changing its no-runtime `return false` to
    // `return true` left tst_models and tst_screen_prompts both green while
    // making `Proposed` reachable with no model behind it. Text checks about a
    // file are not a substitute for running it.
    //
    // client/tests/tst_screen_backend.cpp compiles it, with neither define, and
    // pins that arm. It is named here so dropping the test target is a gate
    // failure rather than a silent return to an unexecuted backend.
    const QString tests = readText(QStringLiteral("client/tests/CMakeLists.txt"));
    QVERIFY(tests.contains(QStringLiteral("tst_screen_backend")));
    QVERIFY(tests.contains(QStringLiteral("client/vision-onnx/OnnxScreenBackend.cpp")));
    QVERIFY(QFileInfo(QDir(clientRoot())
                          .filePath(QStringLiteral("client/tests/tst_screen_backend.cpp")))
                .isFile());
}

void TstModels::theProductionRootReportsWhyScreeningIsUnavailable()
{
    // refuseReason() exists so a false ready() is a fixable sentence rather
    // than a support call. Until review round 1 nothing in the product read
    // it, which is the same shape as an export nothing imports: it compiles,
    // it reads like working code, and it does nothing.
    const QString root = readText(QStringLiteral("app/AppServices.cpp"));
    QVERIFY(root.contains(QStringLiteral("refuseReason()")));
}

void TstModels::cmakeSaysHowToGetTheScreenModelWhenItIsAbsent()
{
    // The absent case used to be silent, and EXISTS() is evaluated once at
    // configure time. Fetching the weights and rebuilding therefore changes
    // nothing at all, with no line of output anywhere saying why. The message
    // is the only thing that closes that loop.
    const QString cmake = readText(QStringLiteral("app/cmake/TpOnnxRuntime.cmake"));
    QVERIFY(cmake.contains(QStringLiteral("fetch-models.ps1")));
    QVERIFY(cmake.contains(QStringLiteral("configure again")));
}

void TstModels::fetchScriptSaysToConfigureAgainAfterADownload()
{
    // Same loop from the other end. A successful download is not a build that
    // can screen until CMake has looked at the file.
    const QString script = readText(QStringLiteral("app/tools/fetch-models.ps1"));
    QVERIFY(script.contains(QStringLiteral("configure again")));
}

void TstModels::fixtureBuilderRecordsTheCropItFedTheModel()
{
    // Two CLIP preprocessors, one of which ships. The crop the Python side fed
    // the model is written beside the embeddings so the Qt side can be held
    // against it; without the recording, the calibration and the shipped
    // pixels could drift apart with no gate saying so.
    const QString builder = readText(QStringLiteral("app/tools/make-screen-fixtures.py"));
    QVERIFY(builder.contains(QStringLiteral("passport_crop_224.png")));
    QVERIFY(QFileInfo(QDir(clientRoot())
                          .filePath(QStringLiteral("client/fixtures/screening/passport_crop_224.png")))
                .isFile());
}

void TstModels::theWindowsRuntimePinHasAConsumer()
{
    // TP_ONNXRUNTIME_WIN_X64_SHA256 was recorded in the root CMakeLists and in
    // app/CMakeLists, and cmakeRecordsWinX64ZipSha256 above asserted it was
    // written down - but nothing read it. A pin nobody consumes is the C46
    // shape: it compiles, it reads like wiring, and it does nothing. The
    // consumer is the fetch script, and it must use this exact value.
    const QString rootCmake = readText(QStringLiteral("CMakeLists.txt"));
    const QRegularExpressionMatch pin =
        QRegularExpression(
            QStringLiteral("TP_ONNXRUNTIME_WIN_X64_SHA256 \"([0-9a-f]{64})\""))
            .match(rootCmake);
    QVERIFY(pin.hasMatch());

    const QString script = readText(QStringLiteral("app/tools/fetch-models.ps1"));
    QVERIFY2(script.contains(pin.captured(1)),
             "the recorded win-x64 sha256 is used by nothing");
}

void TstModels::fetchScriptFetchesTheWindowsRuntimeUnderThatPin()
{
    // The archive follows the weights' rule, not the face models': pinned URL,
    // pinned sha256, never in the tree. It lands in a machine cache rather than
    // app/assets/models, because it is a build dependency and not an asset.
    const QString script = readText(QStringLiteral("app/tools/fetch-models.ps1"));
    QVERIFY(script.contains(QStringLiteral("onnxruntime-win-x64")));
    QVERIFY(script.contains(QStringLiteral("ort-cache")));
    // The same refusal the model row gets. An archive is more opaque than a
    // model, not less: a wrong runtime links and then computes.
    QVERIFY(script.contains(QStringLiteral("sha256 mismatch")));
    QVERIFY(script.contains(QStringLiteral("onnxruntime.dll")));
}

void TstModels::cmakeWiresTheWindowsRuntimeAndShipsItsLibrary()
{
    // TP_HAS_ORT lived inside `if(ANDROID)`, so the desktop app could not run
    // the image encoder however many weights were on disk - and the desktop is
    // one of this project's two shipping platforms. Discovery is now one block
    // for both platforms, and the Windows arm has to carry the import library
    // and put the DLL beside the exe, or the app builds and will not start.
    const QString cmake = readText(QStringLiteral("app/cmake/TpOnnxRuntime.cmake"));
    QVERIFY(cmake.contains(QStringLiteral("TP_HAS_ORT_RUNTIME")));
    QVERIFY(cmake.contains(QStringLiteral("onnxruntime.lib")));
    QVERIFY(cmake.contains(QStringLiteral("onnxruntime.dll")));
    QVERIFY(cmake.contains(QStringLiteral("ort-cache")));
    // ORT_API_MANUAL_INIT is the Android arm's contract with dlopen. A Windows
    // build links the import library, so defining it there would leave
    // Ort::GetApi() pointing at nothing.
    const QString onnx = readText(QStringLiteral("client/vision-onnx/CMakeLists.txt"));
    const int manual = onnx.count(QStringLiteral("ORT_API_MANUAL_INIT"));
    QCOMPARE(manual, 1);
    QVERIFY(onnx.contains(QStringLiteral("target_compile_definitions(TripPlannerOnnx PUBLIC TP_HAS_ORT)")));
}

void TstModels::cmakeDoesNotEmbedWeightsNothingCanRun()
{
    // 89 MB into every binary, keyed on the file being present and on nothing
    // else. A desktop build with the weights fetched carried all of them into
    // TripPlannerApp.exe and could not read one byte, and said
    // "this build carries no screening model" while holding it.
    const QString cmake = readText(QStringLiteral("app/cmake/TpOnnxRuntime.cmake"));
    const int runtimeGate = cmake.indexOf(QStringLiteral("TP_HAS_ORT_RUNTIME"));
    const int modelGate = cmake.indexOf(QStringLiteral("set(TP_HAS_SCREEN_MODEL OFF)"));
    QVERIFY(runtimeGate >= 0);
    QVERIFY(modelGate >= 0);
    // Discovery first, or the model block cannot ask the question.
    QVERIFY(runtimeGate < modelGate);
    QVERIFY(cmake.contains(QStringLiteral("if(NOT TP_HAS_ORT_RUNTIME)")));
}

void TstModels::aRuntimeBuildIsProvedByATestThatRunsTheModel()
{
    // The one assertion in this file that is about behaviour rather than text.
    // A build that links ORT must be held to producing the recorded embedding
    // for the recorded crop, because everything else here would stay green if
    // the runtime linked and computed nonsense.
    const QString tests = readText(QStringLiteral("app/tests/CMakeLists.txt"));
    QVERIFY(tests.contains(QStringLiteral("tst_screen_runtime")));
    QVERIFY(tests.contains(QStringLiteral("TP_HAS_ORT_RUNTIME")));
    QVERIFY(QFileInfo(QDir(clientRoot())
                          .filePath(QStringLiteral("app/tests/tst_screen_runtime.cpp")))
                .isFile());
}

QTEST_MAIN(TstModels)
#include "tst_models.moc"
