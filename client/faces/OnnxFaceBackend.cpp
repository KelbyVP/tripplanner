#include "faces/OnnxFaceBackend.h"

#include <QDir>

namespace {
const char kYunet[] = "yunet.onnx";
const char kSface[] = "sface.onnx";
}

OnnxFaceBackend::OnnxFaceBackend(const QString &modelDir)
    : m_yunet(QDir(modelDir).filePath(QLatin1String(kYunet)))
    , m_sface(QDir(modelDir).filePath(QLatin1String(kSface)))
{
}

QVector<DetectedFace> OnnxFaceBackend::detect(const QByteArray &)
{
    // Models live at app/assets/models/{yunet,sface}.onnx. ctest never loads them.
    Q_UNUSED(m_yunet);
    return {};
}

QVector<float> OnnxFaceBackend::embed(const QByteArray &, const DetectedFace &)
{
    Q_UNUSED(m_sface);
    return {};
}
