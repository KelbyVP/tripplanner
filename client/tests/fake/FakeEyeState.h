#pragma once

#include "EyeState.h"

#include <QHash>

/// Scripted eye labels. ctest never loads ocec.onnx.
class FakeEyeState : public EyeState
{
public:
    QHash<QString, EyeResult> scripted;
    mutable int classifyCount{0};

    EyeResult classify(const QString &itemId, const QImage &) const override
    {
        ++classifyCount;
        return scripted.value(itemId, EyeResult::NoFace);
    }
};
