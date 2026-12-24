#include "vision-onnx/OrtRuntime.h"
#include "vision-onnx/OrtSession.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QFile>
#include <QFileInfo>

namespace {

constexpr qint64 kSampleWindow = 64 * 1024;

QByteArray sampleHashOf(const QByteArray& bytes)
{
    QByteArray sample;
    if (bytes.size() <= kSampleWindow * 2) {
        sample = bytes;
    } else {
        sample = bytes.left(kSampleWindow);
        sample.append(bytes.right(kSampleWindow));
    }
    return QCryptographicHash::hash(sample, QCryptographicHash::Sha256).toHex();
}

} // namespace

OrtRuntime& OrtRuntime::instance()
{
    static OrtRuntime s_instance;
    return s_instance;
}

OrtRuntime::OrtRuntime() = default;

OrtRuntime::~OrtRuntime()
{
#ifdef TP_HAS_ORT
    // Session teardown during process exit locks a mutex ONNX Runtime has
    // already destroyed, and that abort takes the next launch down with it.
    // Drop the sessions while the env is still alive, then leak the env.
    m_sessions.clear();
    m_env.release();
#endif
}

bool OrtRuntime::initialize()
{
    QMutexLocker locker(&m_mutex);
    if (m_initialized) {
        return true;
    }
    if (!ortEnsure()) {
        return false;
    }
#ifdef TP_HAS_ORT
    try {
        m_env = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "tp-runtime");
        m_initialized = true;
        return true;
    } catch (const std::exception& e) {
        qWarning() << "[OrtRuntime] Failed to initialize Ort::Env:" << e.what();
        return false;
    }
#else
    m_initialized = true;
    return true;
#endif
}

OrtRuntime::ModelStamp OrtRuntime::modelStampFor(const QString& modelPath)
{
    ModelStamp stamp;
    const QFileInfo info(modelPath);
    stamp.exists = info.exists() && info.isFile();
    if (!stamp.exists)
        return stamp;
    stamp.size = info.size();
    stamp.mtimeMs = info.lastModified().toMSecsSinceEpoch();

    QFile file(modelPath);
    if (!file.open(QIODevice::ReadOnly))
        return stamp;
    QByteArray sample;
    if (stamp.size <= kSampleWindow * 2) {
        sample = file.readAll();
    } else {
        sample = file.read(kSampleWindow);
        if (file.seek(stamp.size - kSampleWindow))
            sample.append(file.read(kSampleWindow));
    }
    stamp.sampleHash = QCryptographicHash::hash(sample, QCryptographicHash::Sha256).toHex();
    return stamp;
}

OrtRuntime::ModelStamp OrtRuntime::stampFromBytes(const QString& modelPath,
                                                  const QByteArray& bytes)
{
    ModelStamp stamp;
    stamp.exists = true;
    stamp.size = bytes.size();
    const QFileInfo info(modelPath);
    stamp.mtimeMs = info.exists() ? info.lastModified().toMSecsSinceEpoch() : -1;
    stamp.sampleHash = sampleHashOf(bytes);
    return stamp;
}

void OrtRuntime::rememberFailureLocked(const QString& modelPath,
                                       const QString& reason,
                                       const ModelStamp& stamp)
{
    m_failures[modelPath] = FailureEntry{reason, stamp};
}

bool OrtRuntime::validateModelFileLocked(const QString& modelPath,
                                         const ByteValidator& validator,
                                         QByteArray* bytesOut,
                                         QString* reason)
{
    const auto failIt = m_failures.find(modelPath);
    if (failIt != m_failures.end()) {
        const ModelStamp current = modelStampFor(modelPath);
        if (failIt->second.stamp == current) {
            if (reason)
                *reason = failIt->second.reason;
            return false;
        }
        // The file on disk changed, appeared or was repaired. Drop the cached
        // failure and give the validator another look, without a restart.
        m_failures.erase(failIt);
    }

    const QByteArray bytes = ortLoadModelBytes(modelPath, ".onnx");
    if (bytesOut)
        *bytesOut = bytes;
    if (bytes.isEmpty()) {
        const QString refusal =
            QStringLiteral("Model bytes empty or file not found: %1").arg(modelPath);
        rememberFailureLocked(modelPath, refusal, modelStampFor(modelPath));
        if (reason)
            *reason = refusal;
        return false;
    }

    if (validator) {
        QString refusalReason;
        if (!validator(bytes, refusalReason)) {
            const QString refusal = refusalReason.isEmpty()
                ? QStringLiteral("Byte validation rejected model")
                : refusalReason;
            rememberFailureLocked(modelPath, refusal, stampFromBytes(modelPath, bytes));
            if (reason)
                *reason = refusal;
            return false;
        }
    }

    m_failures.erase(modelPath);
    return true;
}

bool OrtRuntime::validateModelFile(const QString& modelPath,
                                   const ByteValidator& validator,
                                   QString* reason)
{
    QMutexLocker locker(&m_mutex);
    return validateModelFileLocked(modelPath, validator, nullptr, reason);
}

#ifdef TP_HAS_ORT
Ort::Env& OrtRuntime::env()
{
    if (!m_env) {
        initialize();
    }
    return *m_env;
}

std::shared_ptr<Ort::Session> OrtRuntime::sessionFor(
    const QString& modelPath,
    ByteValidator validator,
    const Ort::SessionOptions* options)
{
    QMutexLocker locker(&m_mutex);
    auto it = m_sessions.find(modelPath);
    if (it != m_sessions.end()) {
        return it->second;
    }

    if (!m_initialized) {
        if (!ortEnsure()) {
            const ModelStamp stamp = modelStampFor(modelPath);
            rememberFailureLocked(modelPath, QStringLiteral("ortEnsure failed"), stamp);
            return nullptr;
        }
        try {
            m_env = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "tp-runtime");
            m_initialized = true;
        } catch (const std::exception& e) {
            rememberFailureLocked(modelPath, QString::fromUtf8(e.what()),
                                  modelStampFor(modelPath));
            return nullptr;
        }
    }

    QByteArray bytes;
    QString reason;
    if (!validateModelFileLocked(modelPath, validator, &bytes, &reason))
        return nullptr;

    Ort::SessionOptions defaultOpts;
    if (!options) {
        defaultOpts = ortSessionOpts();
    }
    const Ort::SessionOptions& opts = options ? *options : defaultOpts;

    try {
        auto session = std::make_shared<Ort::Session>(
            *m_env,
            bytes.constData(),
            static_cast<size_t>(bytes.size()),
            opts);
        m_sessions[modelPath] = session;
        m_failures.erase(modelPath);
        return session;
    } catch (const std::exception& e) {
        const QString refusal = QString::fromUtf8(e.what());
        rememberFailureLocked(modelPath, refusal, stampFromBytes(modelPath, bytes));
        qWarning() << "[OrtRuntime] Session creation failed for" << modelPath << '-' << e.what();
        return nullptr;
    }
}
#endif

bool OrtRuntime::isReady(const QString& modelPath) const
{
    QMutexLocker locker(&m_mutex);
#ifdef TP_HAS_ORT
    return m_sessions.find(modelPath) != m_sessions.end();
#else
    Q_UNUSED(modelPath);
    return false;
#endif
}

bool OrtRuntime::isFailed(const QString& modelPath) const
{
    QMutexLocker locker(&m_mutex);
    return m_failures.find(modelPath) != m_failures.end();
}

QString OrtRuntime::failureReason(const QString& modelPath) const
{
    QMutexLocker locker(&m_mutex);
    auto it = m_failures.find(modelPath);
    if (it != m_failures.end()) {
        return it->second.reason;
    }
    return {};
}

void OrtRuntime::markFailed(const QString& modelPath, const QString& reason)
{
    QMutexLocker locker(&m_mutex);
    m_failures[modelPath] = FailureEntry{reason, modelStampFor(modelPath)};
}
