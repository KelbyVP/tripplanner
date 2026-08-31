#pragma once

#include "capture/EyeState.h"

#include <QSet>
#include <QString>

/// In-memory eye model. ctest never loads the ONNX session.
class FakeEyeClassifier : public EyeClassifier
{
public:
    QSet<QString> closedCrops;
    bool closeAny{false};
    mutable int calls{0};
    mutable QByteArray lastCrop;

    bool isClosed(const QByteArray &crop) const override
    {
        ++calls;
        lastCrop = crop;
        if (closeAny)
            return !crop.isEmpty();
        return closedCrops.contains(QString::fromLatin1(crop));
    }
};
