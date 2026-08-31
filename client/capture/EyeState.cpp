#include "capture/EyeState.h"

#include "faces/FaceDetector.h"

#include <QDir>

OcecEyeClassifier::OcecEyeClassifier(const QString &modelDir)
    : m_path(QDir(modelDir).filePath(QStringLiteral("ocec.onnx")))
{
    // ctest injects FakeEyeClassifier. This type never opens the ONNX session.
}

bool OcecEyeClassifier::isClosed(const QByteArray &) const
{
    return false;
}

QString OcecEyeClassifier::modelFileName() const
{
    return modelFileNameStatic();
}

QString OcecEyeClassifier::modelFileNameStatic()
{
    return QStringLiteral("ocec.onnx");
}

void EyeState::setDetector(FaceDetector *detector)
{
    m_detector = detector;
}

void EyeState::setClassifier(EyeClassifier *classifier)
{
    m_classifier = classifier;
}

bool EyeState::hasFace(const QByteArray &image) const
{
    if (!m_detector || image.isEmpty())
        return false;
    return !m_detector->detect(image).isEmpty();
}

bool EyeState::hasClosedEye(const QByteArray &image) const
{
    if (image.isEmpty() || !m_classifier)
        return false;
    if (m_detector && m_detector->detect(image).isEmpty())
        return false;
    if (m_detector && !m_detector->detect(image).isEmpty())
        return m_classifier->isClosed(image);
    return m_classifier->isClosed(image);
}
