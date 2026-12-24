#include "vision-onnx/OnnxScreenBackend.h"

#include "vision-onnx/OrtRuntime.h"
#include "vision-onnx/OrtSession.h"
#include "screening/ScreenImagePrep.h"

#include <QDir>
#include <QFileInfo>

#include <mutex>
#include <vector>

#if defined(TP_HAS_ORT)
#include <onnxruntime_cxx_api.h>
#endif

namespace {

const char kModel[] = "clip_vision_int8.onnx";
const char kPrompts[] = "screen_prompts.json";

// CLIP ViT-B/32 takes 224 and gives back 512. Both are properties of the
// weights, and ScreenPrompts::parse refuses a table whose embedding_dim
// disagrees with what the model actually returned.
constexpr int kSide = 224;

#if defined(TP_HAS_ORT)
std::shared_ptr<Ort::Session> openValidatedScreenSession(
    const QString &modelPath, const std::optional<ScreenPrompts> &prompts)
{
    return OrtRuntime::instance().sessionFor(
        modelPath,
        [&prompts](const QByteArray &bytes, QString &reason) {
            if (!prompts) {
                reason = QStringLiteral("the screening prompt table is not on this device");
                return false;
            }
            if (!prompts->matchesModel(bytes)) {
                reason = QStringLiteral("the screening model does not match the prompt table");
                return false;
            }
            return true;
        });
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

void OnnxScreenBackend::logRefusalOnce() const
{
    static std::once_flag flag;
    std::call_once(flag, [this]() {
        const QString reason = refuseReason();
        if (!reason.isEmpty()) {
            qInfo("Screening unavailable: %s", qUtf8Printable(reason));
        }
    });
}

bool OnnxScreenBackend::ready() const
{
#if defined(TP_HAS_ORT) && defined(TP_HAS_SCREEN_MODEL)
    constexpr bool hasModelSource = true;
#elif defined(TP_HAS_ORT)
    const bool hasModelSource = !m_modelPath.isEmpty() && QFileInfo::exists(m_modelPath);
#endif
#if defined(TP_HAS_ORT)
    if (!hasModelSource) {
        const_cast<OnnxScreenBackend *>(this)->m_why =
            QStringLiteral("this build carries no screening model");
        logRefusalOnce();
        return false;
    }
    if (!m_prompts) {
        logRefusalOnce();
        return false;
    }
    if (OrtRuntime::instance().isFailed(m_modelPath)) {
        const_cast<OnnxScreenBackend *>(this)->m_why = OrtRuntime::instance().failureReason(m_modelPath);
        logRefusalOnce();
        return false;
    }
    auto session = openValidatedScreenSession(m_modelPath, m_prompts);
    if (!session) {
        const_cast<OnnxScreenBackend *>(this)->m_why = OrtRuntime::instance().failureReason(m_modelPath);
        logRefusalOnce();
        return false;
    }
    const_cast<OnnxScreenBackend *>(this)->m_why = QString();
    return true;
#else
    const_cast<OnnxScreenBackend *>(this)->m_why =
        QStringLiteral("this build has no on-device model runtime");
    logRefusalOnce();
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
    constexpr bool hasModelSource = true;
#elif defined(TP_HAS_ORT)
    const bool hasModelSource = !m_modelPath.isEmpty() && QFileInfo::exists(m_modelPath);
#endif
#if defined(TP_HAS_ORT)
    if (!hasModelSource || !m_prompts)
        return reading;

    auto session = openValidatedScreenSession(m_modelPath, m_prompts);
    if (!session) {
        const_cast<OnnxScreenBackend *>(this)->m_why = OrtRuntime::instance().failureReason(m_modelPath);
        return reading;
    }

    // Everything below the run is the pure half's. This file may not decide.
    const QVector<float> tensor = screenClipTensor(image, kSide);
    if (tensor.isEmpty())
        return reading;

    try {
        std::vector<float> blob(tensor.cbegin(), tensor.cend());
        Ort::AllocatorWithDefaultOptions allocator;
        auto inName = session->GetInputNameAllocated(0, allocator);
        auto outName = session->GetOutputNameAllocated(0, allocator);
        const char *inNames[] = {inName.get()};
        const char *outNames[] = {outName.get()};
        Ort::MemoryInfo memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const int64_t shape[4] = {1, 3, kSide, kSide};
        Ort::Value input = Ort::Value::CreateTensor<float>(
            memory, blob.data(), blob.size(), shape, 4);
        auto outputs = session->Run(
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
