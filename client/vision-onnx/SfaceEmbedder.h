#pragma once

#include "faces/FaceDetector.h"

#include <QString>

/// Production SFace session. The embedding length is kSfaceDim.
class SfaceEmbedder
{
public:
    explicit SfaceEmbedder(const QString &modelPath);

    bool ready() const;
    QVector<float> embed(const QByteArray &image, const DetectedFace &face) const;

private:
    QString m_model;
};
