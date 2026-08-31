#pragma once

#include "faces/FaceDetector.h"
#include "faces/FaceEmbedder.h"

/// In-memory detector/embedder. ctest never loads yunet.onnx / sface.onnx.
class FakeFaceDetector : public FaceDetector
{
public:
    int calls{0};
    QVector<DetectedFace> next;

    QVector<DetectedFace> detect(const QByteArray &) override
    {
        ++calls;
        return next;
    }
};

class FakeFaceEmbedder : public FaceEmbedder
{
public:
    int calls{0};
    QVector<float> next = QVector<float>(128, 0.f);

    QVector<float> embed(const QByteArray &, const DetectedFace &) override
    {
        ++calls;
        return next;
    }
};
