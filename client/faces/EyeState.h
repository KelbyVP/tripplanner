#pragma once

#include "media/IEyeClassifier.h"

#include <QByteArray>
#include <QString>

class FaceDetector;

class EyeClassifier
{
public:
    virtual ~EyeClassifier() = default;
    virtual bool isClosed(const QByteArray &crop) const = 0;
};

/// The long edge the face detector's own letterbox pads to.
int eyeStageMinLongEdge();

/// The image stage 1 must hand the detector.
QByteArray eyeStageImage(const QByteArray &full);

class EyeState : public IEyeClassifier
{
public:
    void setDetector(FaceDetector *detector);
    void setClassifier(EyeClassifier *classifier);
    bool hasFace(const QByteArray &image) const;
    bool hasClosedEye(const QByteArray &image) const override;
    QByteArray stageImage(const QByteArray &full) const override;

private:
    FaceDetector *m_detector{nullptr};
    EyeClassifier *m_classifier{nullptr};
};
