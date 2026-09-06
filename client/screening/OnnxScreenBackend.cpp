#include "screening/OnnxScreenBackend.h"

#include "faces/OrtSession.h"
#include "screening/ScreenImagePrep.h"

#include <QDir>

#include <vector>

#if defined(TP_HAS_ORT) && defined(TP_HAS_SCREEN_MODEL)
#include <onnxruntime_cxx_api.h>
#endif

namespace {

const char kModel[] = "clip_vision_int8.onnx";
const char kPrompts[] = "screen_prompts.json";

// CLIP ViT-B/32 takes 224 and gives back 512. Both are properties of the
// weights, and ScreenPrompts::parse refuses a table whose embedding_dim
// disagrees with what the model actually returned.
constexpr int kSide = 224;

#if defined(TP_HAS_ORT) && defined(TP_HAS_SCREEN_MODEL)

struct Session {
    Ort::Env env;
    Ort::Session vision;
    Session(const QByteArray &bytes)
        : env(ORT_LOGGING_LEVEL_WARNING, "tp-screen")
        , vision(env, bytes.constData(), static_cast<size_t>(bytes.size()), ortSessionOpts())
    {
    }
};

/// One session for the process. Opened once, and a failure to open is
/// remembered as a failure - retrying a broken model on every still would turn
/// one held-back item into a stall.
Session *sessionFor(const QString &path, const ScreenPrompts &prompts, QString *why)
{
    static Session *session = nullptr;
    static bool tried = false;
    static QString reason;
    if (tried) {
        *why = reason;
        return session;
    }
    tried = true;
    if (!ortEnsure()) {
        reason = QStringLiteral("ONNX Runtime did not load");
        *why = reason;
        return nullptr;
    }
    const QByteArray bytes = ortLoadModelBytes(path, kModel);
    if (bytes.isEmpty()) {
        reason = QStringLiteral("the screening model is not on this device");
        *why = reason;
        return nullptr;
    }
    // The same pair CMake checked, checked again here. CMake sees the source
    // tree; this sees what actually shipped, and only one of those is what runs.
    if (!prompts.matchesModel(bytes)) {
        reason = QStringLiteral("the screening model does not match the prompt table");
        *why = reason;
        return nullptr;
    }
    try {
        session = new Session(bytes);
    } catch (const Ort::Exception &) {
        session = nullptr;
        reason = QStringLiteral("the screening model would not open");
    }
    *why = reason;
    return session;
}

#endif

} // namespace

OnnxScreenBackend::OnnxScreenBackend(const QString &modelDir)
    : m_modelPath(QDir(modelDir).filePath(QLatin1String(kModel)))
    , m_promptsPath(QDir(modelDir).filePath(QLatin1String(kPrompts)))
{
    // The table loads in every build, with or without a runtime. A build that
    // cannot classify should still be able to say why in a sentence.
    const QByteArray json = ortLoadModelBytes(m_promptsPath, kPrompts);
    if (json.isEmpty()) {
        m_why = QStringLiteral("the screening prompt table is not on this device");
        return;
    }
    m_prompts = ScreenPrompts::parse(json, &m_why);
}

QString OnnxScreenBackend::modelFileNameStatic()
{
    return QString::fromLatin1(kModel);
}

QString OnnxScreenBackend::promptsFileNameStatic()
{
    return QString::fromLatin1(kPrompts);
}

void OnnxScreenBackend::setFaceOracle(const IScreenFaceOracle *oracle)
{
    m_oracle = oracle;
}

QString OnnxScreenBackend::refuseReason() const
{
    return m_why;
}

bool OnnxScreenBackend::ready() const
{
#if defined(TP_HAS_ORT) && defined(TP_HAS_SCREEN_MODEL)
    if (!m_prompts)
        return false;
    QString why;
    const bool open = sessionFor(m_modelPath, *m_prompts, &why) != nullptr;
    const_cast<OnnxScreenBackend *>(this)->m_why = open ? QString() : why;
    return open;
#elif !defined(TP_HAS_ORT)
    // The shipped state of a clean clone: the app builds, the gate is green,
    // every item is held back and `Share this day with the trip` stays
    // unavailable.
    //
    // Which half is missing is the whole value of this sentence, and saying
    // "model" for both is what made it useless. A desktop build fetched the
    // 89 MB of weights, embedded them, defined no TP_HAS_ORT, and reported
    // that it carried no model - so the fix it pointed at was the file that
    // was already on disk. app/CMakeLists.txt now refuses to embed weights
    // this build cannot run, and this arm names the runtime.
    const_cast<OnnxScreenBackend *>(this)->m_why =
        QStringLiteral("this build has no on-device model runtime");
    return false;
#else
    const_cast<OnnxScreenBackend *>(this)->m_why =
        QStringLiteral("this build carries no screening model");
    return false;
#endif
}

ScreenModelKey OnnxScreenBackend::modelKey() const
{
    if (!ready())
        return {};
    ScreenModelKey key;
    key.modelId = QString::fromLatin1(kModel);
    key.modelSha256 = m_prompts->modelSha256();
    key.promptsVersion = m_prompts->promptsVersion();
    return key;
}

ScreenReading OnnxScreenBackend::classify(const QByteArray &image)
{
    ScreenReading reading;
#if defined(TP_HAS_ORT) && defined(TP_HAS_SCREEN_MODEL)
    if (!m_prompts)
        return reading;
    QString why;
    Session *session = sessionFor(m_modelPath, *m_prompts, &why);
    if (!session)
        return reading;

    // Everything below the run is the pure half's. This file may not decide.
    const QVector<float> tensor = screenClipTensor(image, kSide);
    if (tensor.isEmpty())
        return reading;

    try {
        std::vector<float> blob(tensor.cbegin(), tensor.cend());
        Ort::AllocatorWithDefaultOptions allocator;
        auto inName = session->vision.GetInputNameAllocated(0, allocator);
        auto outName = session->vision.GetOutputNameAllocated(0, allocator);
        const char *inNames[] = {inName.get()};
        const char *outNames[] = {outName.get()};
        Ort::MemoryInfo memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const int64_t shape[4] = {1, 3, kSide, kSide};
        Ort::Value input = Ort::Value::CreateTensor<float>(
            memory, blob.data(), blob.size(), shape, 4);
        auto outputs = session->vision.Run(
            Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 1);
        if (outputs.empty())
            return reading;
        const auto info = outputs[0].GetTensorTypeAndShapeInfo();
        const size_t count = info.GetElementCount();
        if (count != size_t(m_prompts->embeddingDim()))
            return reading;
        const float *data = outputs[0].GetTensorData<float>();
        if (!data)
            return reading;
        // static_cast rather than `int(count)`: the functional-cast spelling
        // makes this line a function DECLARATION returning QVector<float> and
        // taking an int named count, and `score(embedding, ...)` below then
        // passes a function pointer. Nothing in the tree compiled this arm
        // until app/tests/tst_screen_runtime.cpp did, so the whole tensor path
        // sat here reading exactly like working code and would not build.
        QVector<float> embedding(static_cast<qsizetype>(count));
        for (size_t i = 0; i < count; ++i)
            embedding[qsizetype(i)] = data[i];
        if (!screenL2Normalize(embedding))
            return reading;

        const ScreenFaceOracle answer =
            m_oracle ? m_oracle->answerFor(image) : ScreenFaceOracle::Absent;
        const auto findings = m_prompts->score(embedding, answer);
        if (!findings)
            return reading;
        // The one place this backend claims it classified anything. Every
        // return above leaves the reading at CannotClassify, which is what
        // stops a failure reading as a pass.
        reading.state = ScreenReadingState::Classified;
        reading.findings = *findings;
    } catch (const Ort::Exception &) {
        return ScreenReading{};
    }
#else
    Q_UNUSED(image);
#endif
    return reading;
}
