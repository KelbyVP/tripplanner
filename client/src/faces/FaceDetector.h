#pragma once

#include <QImage>
#include <QVector>

/// Axis-aligned face box in image pixels.
struct DetectedFace {
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;
    float score = 0;
};

/// Detects faces in one still. Production is YuNet; tests inject a fake.
class FaceDetector
{
public:
    virtual ~FaceDetector() = default;
    virtual QVector<DetectedFace> detect(const QImage &image) = 0;
};
