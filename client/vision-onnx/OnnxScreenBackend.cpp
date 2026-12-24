#include "vision-onnx/OnnxScreenBackend.h"

#include "vision-onnx/OnnxTaskRunner.h"
#include "vision-onnx/OrtRuntime.h"
#include "vision-onnx/OrtSession.h"
#include "screening/ScreenImagePrep.h"

#include <QDir>
#include <QFileInfo>
#include <QMutex>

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
        m_state->why = QStringLiteral("the screening prompt table is not on this device");
        return;
    }
    m_prompts = ScreenPrompts::parse(json, &m_state->why);
}

OnnxScreenBackend::~OnnxScreenBackend()
{
    if (m_state)
        m_state->cancelled->store(true, std::memory_order_release);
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
    QMutexLocker locker(&m_state->whyMutex);
    return m_state->why;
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
        {
            QMutexLocker locker(&m_state->whyMutex);
            m_state->why = QStringLiteral("this build carries no screening model");
        }
        logRefusalOnce();
        return false;
    }
    if (!m_prompts) {
        logRefusalOnce();
        return false;
    }
    // No cached-failure short-circuit here: sessionFor re-verifies the model
    // file against its content stamp, so a repaired or replaced model becomes
    // usable without a process restart.
    auto session = openValidatedScreenSession(m_modelPath, m_prompts);
    if (!session) {
        {
            QMutexLocker locker(&m_state->whyMutex);
            m_state->why = OrtRuntime::instance().failureReason(m_modelPath);
        }
        logRefusalOnce();
        return false;
    }
    {
        QMutexLocker locker(&m_state->whyMutex);
        m_state->why = QString();
    }
    return true;
#else
    {
        QMutexLocker locker(&m_state->whyMutex);
        m_state->why = QStringLiteral("this build has no on-device model runtime");
    }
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

    // Snapshot everything the worker reads before it leaves this thread. The
    // worker never touches `this`, so destroying the backend from another
    // thread while the tensor runs cannot turn into a use-after-free. The
    // shared cancellation token is set in the destructor and checked by the
    // worker; the caller waits on the runner's semaphore, not an event loop.
    const std::shared_ptr<SharedState> state = m_state;
    const QString modelPath = m_modelPath;
    const std::optional<ScreenPrompts> prompts = m_prompts;
    const IScreenFaceOracle *oracle = m_oracle;
    QString failure;

    OnnxTaskRunner::runAndWait(state->cancelled, [&]() {
        if (OnnxTaskRunner::isCancelled(state->cancelled))
            return;

        auto session = openValidatedScreenSession(modelPath, prompts);
        if (!session) {
            failure = OrtRuntime::instance().failureReason(modelPath);
            return;
        }

        // Everything below the run is the pure half's. This file may not decide.
        const QVector<float> tensor = screenClipTensor(image, kSide);
        if (tensor.isEmpty())
            return;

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
            if (OnnxTaskRunner::isCancelled(state->cancelled))
                return;
            auto outputs = session->Run(
                Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 1);
            if (outputs.empty())
                return;
            const auto info = outputs[0].GetTensorTypeAndShapeInfo();
            const size_t count = info.GetElementCount();
            if (count != size_t(prompts->embeddingDim()))
                return;
            const float *data = outputs[0].GetTensorData<float>();
            if (!data)
                return;

            QVector<float> embedding(static_cast<qsizetype>(count));
            for (size_t i = 0; i < count; ++i)
                embedding[qsizetype(i)] = data[i];
            if (!screenL2Normalize(embedding))
                return;

            const ScreenFaceOracle answer =
                oracle ? oracle->answerFor(image) : ScreenFaceOracle::Absent;
            const auto findings = prompts->score(embedding, answer);
            if (!findings)
                return;
            reading.state = ScreenReadingState::Classified;
            reading.findings = *findings;
        } catch (const Ort::Exception &) {
            reading = ScreenReading{};
        }
    });

    if (!failure.isEmpty() && !OnnxTaskRunner::isCancelled(state->cancelled)) {
        QMutexLocker locker(&state->whyMutex);
        state->why = failure;
    }
#else
    Q_UNUSED(image);
#endif
    return reading;
}
