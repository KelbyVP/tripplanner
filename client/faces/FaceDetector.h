#pragma once

#include <QByteArray>
#include <QVector>

struct DetectedFace {
    float x{0};
    float y{0};
    float w{0};
    float h{0};
    float score{0};
};

class FaceDetector
{
public:
    virtual ~FaceDetector() = default;
    virtual QVector<DetectedFace> detect(const QByteArray &image) = 0;
};
