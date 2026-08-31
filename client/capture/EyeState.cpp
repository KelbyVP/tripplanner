#include "capture/EyeState.h"

#include "faces/FaceDetector.h"

#include <QBuffer>
#include <QImage>
#include <QRect>

#include <algorithm>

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
    if (!m_detector)
        return m_classifier->isClosed(image);
    const QVector<DetectedFace> faces = m_detector->detect(image);
    if (faces.isEmpty())
        return false;
    const QImage img = QImage::fromData(image);
    if (img.isNull())
        return m_classifier->isClosed(image);
    for (const DetectedFace &face : faces) {
        const int x = std::max(0, int(face.x));
        const int y = std::max(0, int(face.y));
        const int w = std::max(1, int(face.w));
        const int h = std::max(1, int(face.h));
        const QImage crop = img.copy(QRect(x, y, w, h));
        QByteArray bytes;
        QBuffer buf(&bytes);
        buf.open(QIODevice::WriteOnly);
        crop.save(&buf, "JPEG", 92);
        if (m_classifier->isClosed(bytes))
            return true;
    }
    return false;
}
