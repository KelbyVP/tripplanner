#pragma once

#include <QByteArray>
#include <QString>

class FaceDetector;

class EyeClassifier
{
public:
    virtual ~EyeClassifier() = default;
    virtual bool isClosed(const QByteArray &crop) const = 0;
};

/// Production classifier. Consumes ocec.onnx; ctest injects FakeEyeClassifier
/// and never constructs this with a model file on disk.
class OcecEyeClassifier : public EyeClassifier
{
public:
    explicit OcecEyeClassifier(const QString &modelDir = {});
    bool isClosed(const QByteArray &crop) const override;
    QString modelFileName() const;
    static QString modelFileNameStatic();

private:
    QString m_path;
};

class EyeState
{
public:
    void setDetector(FaceDetector *detector);
    void setClassifier(EyeClassifier *classifier);
    bool hasFace(const QByteArray &image) const;
    bool hasClosedEye(const QByteArray &image) const;

private:
    FaceDetector *m_detector{nullptr};
    EyeClassifier *m_classifier{nullptr};
};
