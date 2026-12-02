#include "vision-onnx/OrtRuntime.h"
#include "vision-onnx/OrtSession.h"

#include <QDebug>
#include <QFile>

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
    auto failIt = m_failures.find(modelPath);
    if (failIt != m_failures.end()) {
        return nullptr;
    }

    if (!m_initialized) {
        if (!ortEnsure()) {
            m_failures[modelPath] = QStringLiteral("ortEnsure failed");
            return nullptr;
        }
        try {
            m_env = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "tp-runtime");
            m_initialized = true;
        } catch (const std::exception& e) {
            m_failures[modelPath] = QString::fromUtf8(e.what());
            return nullptr;
        }
    }

    const QByteArray bytes = ortLoadModelBytes(modelPath, ".onnx");
    if (bytes.isEmpty()) {
        m_failures[modelPath] = QStringLiteral("Model bytes empty or file not found: %1").arg(modelPath);
        return nullptr;
    }

    if (validator) {
        QString refusalReason;
        if (!validator(bytes, refusalReason)) {
            m_failures[modelPath] = refusalReason.isEmpty() ? QStringLiteral("Byte validation rejected model") : refusalReason;
            return nullptr;
        }
    }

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
        return session;
    } catch (const std::exception& e) {
        m_failures[modelPath] = QString::fromUtf8(e.what());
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
        return it->second;
    }
    return {};
}

void OrtRuntime::markFailed(const QString& modelPath, const QString& reason)
{
    QMutexLocker locker(&m_mutex);
    m_failures[modelPath] = reason;
}
