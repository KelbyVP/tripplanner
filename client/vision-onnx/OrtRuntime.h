#pragma once

#include <QByteArray>
#include <QMutex>
#include <QString>
#include <functional>
#include <map>
#include <memory>

#ifdef TP_HAS_ORT
#include <onnxruntime_cxx_api.h>
#endif

class OrtRuntime {
public:
    using ByteValidator = std::function<bool(const QByteArray& bytes, QString& refusalReason)>;

    static OrtRuntime& instance();
    bool initialize();

#ifdef TP_HAS_ORT
    std::shared_ptr<Ort::Session> sessionFor(
        const QString& modelPath,
        ByteValidator validator = nullptr,
        const Ort::SessionOptions* options = nullptr);
    Ort::Env& env();
#endif

    bool isReady(const QString& modelPath) const;
    bool isFailed(const QString& modelPath) const;
    QString failureReason(const QString& modelPath) const;
    void markFailed(const QString& modelPath, const QString& reason);

private:
    OrtRuntime();
    ~OrtRuntime();
    OrtRuntime(const OrtRuntime&) = delete;
    OrtRuntime& operator=(const OrtRuntime&) = delete;

    mutable QMutex m_mutex;
    bool m_initialized{false};
#ifdef TP_HAS_ORT
    std::unique_ptr<Ort::Env> m_env;
    std::map<QString, std::shared_ptr<Ort::Session>> m_sessions;
#endif
    std::map<QString, QString> m_failures;
};
