#include "EyeState.h"

EyeState::~EyeState() = default;

EyeResult EyeState::classify(const QString &, const QImage &) const
{
    // Stage 1 returns NoFace until a face crop exists.
    return EyeResult::NoFace;
}

QString EyeState::ocecModelPath()
{
    return QStringLiteral("assets/models/ocec.onnx");
}
