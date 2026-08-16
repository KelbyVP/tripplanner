#pragma once

#include "FaceDetector.h"
#include "FaceEmbedder.h"

#include <QImage>
#include <QString>
#include <QVector>

/// Scripted detector. Tests assert call counts. Never loads a model.
class FakeFaceDetector : public FaceDetector
{
public:
    int calls = 0;
    QVector<DetectedFace> next;

    QVector<DetectedFace> detect(const QImage &image) override
    {
        ++calls;
        if (image.isNull())
            return {};
        return next;
    }
};

/// Scripted embedder. Queued vectors, else a unit vector on axis 0.
class FakeFaceEmbedder : public FaceEmbedder
{
public:
    QString id = QStringLiteral("sface");
    int calls = 0;
    QVector<QVector<float>> queue;

    QString modelId() const override { return id; }

    QVector<float> embed(const QImage &faceCrop) override
    {
        ++calls;
        if (faceCrop.isNull())
            return {};
        if (!queue.isEmpty())
            return queue.takeFirst();
        return unit(0);
    }

    static QVector<float> unit(int axis)
    {
        QVector<float> v(128, 0.f);
        if (axis >= 0 && axis < 128)
            v[axis] = 1.f;
        return v;
    }

    static QVector<float> unnormalized()
    {
        QVector<float> v(128, 0.f);
        v[0] = 3.f;
        v[1] = 4.f;
        return v;
    }
};
