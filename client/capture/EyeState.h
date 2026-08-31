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
