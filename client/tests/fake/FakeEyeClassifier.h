#pragma once

#include "capture/EyeState.h"

#include <QSet>
#include <QString>

/// In-memory eye model. ctest never loads the ONNX session.
class FakeEyeClassifier : public EyeClassifier
{
public:
    QSet<QString> closedCrops;
    mutable int calls{0};

    bool isClosed(const QByteArray &crop) const override
    {
        ++calls;
        return closedCrops.contains(QString::fromLatin1(crop));
    }
};
