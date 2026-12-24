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

    /// Validates a model file through the same cache and SHA-256 validator the
    /// ORT session path uses, and is available in builds without ONNX Runtime
    /// so the repair-retry contract is executable in ctest. A cached failure
    /// remembers the file's stamp (existence, size, mtime and a content
    /// sample); a replaced or repaired file invalidates it immediately.
    bool validateModelFile(const QString& modelPath,
                           const ByteValidator& validator,
                           QString* reason = nullptr);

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
    struct ModelStamp {
        bool exists{false};
        qint64 size{-1};
        qint64 mtimeMs{-1};
        QByteArray sampleHash;

        bool operator==(const ModelStamp& other) const
        {
            return exists == other.exists && size == other.size
                && mtimeMs == other.mtimeMs && sampleHash == other.sampleHash;
        }
    };

    struct FailureEntry {
        QString reason;
        ModelStamp stamp;
    };

    OrtRuntime();
    ~OrtRuntime();
    OrtRuntime(const OrtRuntime&) = delete;
    OrtRuntime& operator=(const OrtRuntime&) = delete;

    static ModelStamp modelStampFor(const QString& modelPath);
    static ModelStamp stampFromBytes(const QString& modelPath, const QByteArray& bytes);
    bool validateModelFileLocked(const QString& modelPath,
                                 const ByteValidator& validator,
                                 QByteArray* bytesOut,
                                 QString* reason);
    void rememberFailureLocked(const QString& modelPath,
                               const QString& reason,
                               const ModelStamp& stamp);

    mutable QMutex m_mutex;
    bool m_initialized{false};
#ifdef TP_HAS_ORT
    std::unique_ptr<Ort::Env> m_env;
    std::map<QString, std::shared_ptr<Ort::Session>> m_sessions;
#endif
    std::map<QString, FailureEntry> m_failures;
};
