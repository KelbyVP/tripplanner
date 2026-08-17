#pragma once

#include <QImage>
#include <QString>

enum class EyeResult { Open, Closed, NoFace };

/// Stage 1. Until faces land, classify is a no-op. ctest injects a fake.
class EyeState
{
public:
    virtual ~EyeState();
    virtual EyeResult classify(const QString &itemId, const QImage &thumb) const;
    static QString ocecModelPath();
};
