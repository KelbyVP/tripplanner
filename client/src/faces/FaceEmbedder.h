#pragma once

#include <QImage>
#include <QString>
#include <QVector>

/// 128-d SFace embedding. Tests inject a fake so ctest never loads a model.
class FaceEmbedder
{
public:
    virtual ~FaceEmbedder() = default;
    virtual QString modelId() const = 0;
    virtual QVector<float> embed(const QImage &faceCrop) = 0;
};
