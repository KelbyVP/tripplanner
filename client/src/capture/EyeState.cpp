#include "EyeState.h"

EyeState::~EyeState() = default;

EyeResult EyeState::classify(const QString &, const QImage &) const
{
    // YuNet crops live on the faces draft. Until that lands, stage 1 is a no-op.
    return EyeResult::NoFace;
}

QString EyeState::ocecModelPath()
{
    return QStringLiteral("assets/models/ocec.onnx");
}
