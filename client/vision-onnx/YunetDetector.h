#pragma once

#include "faces/FaceDetector.h"

#include <QString>

/// Production YuNet session. FaceProbe and OnnxFaceBackend both call this.
class YunetDetector
{
public:
    explicit YunetDetector(const QString &modelPath);

    bool ready() const;
    QVector<DetectedFace> detect(const QByteArray &image) const;

private:
    QString m_model;
};
