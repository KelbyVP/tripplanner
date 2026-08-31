#pragma once

#include "faces/FaceDetector.h"

#include <QByteArray>
#include <QVector>

class FaceEmbedder
{
public:
    virtual ~FaceEmbedder() = default;
    virtual QVector<float> embed(const QByteArray &image, const DetectedFace &face) = 0;
};
