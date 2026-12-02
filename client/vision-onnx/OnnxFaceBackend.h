#pragma once

#include "faces/FaceDetector.h"
#include "faces/FaceEmbedder.h"

#include <QString>

/// YuNet detect + SFace 128-d embed. Linked on TripPlannerApp only. ctest never loads it.
class OnnxFaceBackend : public FaceDetector, public FaceEmbedder
{
public:
    explicit OnnxFaceBackend(const QString &modelDir = {});

    QVector<DetectedFace> detect(const QByteArray &image) override;
    QVector<float> embed(const QByteArray &image, const DetectedFace &face) override;

private:
    QString m_yunet;
    QString m_sface;
};
