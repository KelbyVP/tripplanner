#pragma once

#include "faces/FaceDetector.h"
#include "faces/FaceEmbedder.h"

/// In-memory detector/embedder. ctest never loads yunet.onnx / sface.onnx.
class FakeFaceDetector : public FaceDetector
{
public:
    int calls{0};
    QVector<DetectedFace> next;
    /// Every image the detector was handed, so a caller can be held to the size it fed.
    QVector<QByteArray> seen;

    QVector<DetectedFace> detect(const QByteArray &image) override
    {
        ++calls;
        seen.append(image);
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
