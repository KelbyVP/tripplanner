#pragma once

#include <QByteArray>
#include <QVector>

struct DetectedFace {
    float x{0};
    float y{0};
    float w{0};
    float h{0};
    float score{0};
    bool hasLandmarks{false};
    float rightEyeX{0};
    float rightEyeY{0};
    float leftEyeX{0};
    float leftEyeY{0};
    bool hasNose{false};
    float noseX{0};
    float noseY{0};
};

class FaceDetector
{
public:
    virtual ~FaceDetector() = default;
    virtual QVector<DetectedFace> detect(const QByteArray &image) = 0;
};
