#include "faces/EyeState.h"

#include "faces/FaceDetector.h"
#include "faces/FaceModelSpec.h"
#include "faces/UprightImage.h"

#include <QBuffer>
#include <QImage>
#include <QImageIOHandler>
#include <QImageReader>
#include <QRect>
#include <QSize>

#include <algorithm>
#include <cmath>

// The detector letterboxes its input to the model's own tensor edge, kYunetInput for the
// vendored yunet.onnx (OnnxFaceBackend::detect). The scan used to hand this stage
// `LibraryItem::thumbnail`, 64 px on the long edge and JPEG 70, a replica built for the block
// hash and the chip; by the time YuNet saw it, it was a 5x upscale of that replica. W1
// measured the cost over 413 photographs on 2026-09-03: a face was found on the thumbnail in
// 33 frames (8.0%) against 248 (60.0%) on the frame itself. The model edge is the whole of
// what the detector reads and not one pixel more -- going past it only decodes detail the
// letterbox is about to throw away.
int eyeStageMinLongEdge()
{
    return kYunetInput;
}

QByteArray eyeStageImage(const QByteArray &full)
{
    if (full.isEmpty())
        return {};
    const int edge = eyeStageMinLongEdge();
    QBuffer source;
    source.setData(full);
    source.open(QIODevice::ReadOnly);
    QImageReader reader(&source);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    const bool hasExifTransform =
        reader.transformation() != QImageIOHandler::TransformationNone;
    // Already at or under the detector's edge with no EXIF rotation, or bytes no reader can size
    // at all: passing them straight through spends no JPEG generation and leaves the detector
    // answering on the original upright bytes.
    if (!hasExifTransform && qMax(size.width(), size.height()) <= edge)
        return full;
    if (size.isValid() && qMax(size.width(), size.height()) > edge) {
        QSize want = size;
        want.scale(edge, edge, Qt::KeepAspectRatio);
        reader.setScaledSize(QSize(qMax(1, want.width()), qMax(1, want.height())));
    }
    const QImage img = reader.read();
    // Whatever the reader recovers goes over at the edge. A read that recovers nothing at all
    // saves nothing, and hasClosedEye() reads empty bytes as no face -- fail-closed, and the
    // same answer the oversized original would have earned.
    QByteArray out;
    QBuffer sink(&out);
    sink.open(QIODevice::WriteOnly);
    img.save(&sink, "JPEG", 92);
    return out;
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
    if (!m_detector)
        return m_classifier->isClosed(image);
    const QVector<DetectedFace> faces = m_detector->detect(image);
    if (faces.isEmpty())
        return false;
    const QImage img = decodeUprightImage(image);
    if (img.isNull())
        return m_classifier->isClosed(image);
    auto classifyCrop = [&](const QRect &raw, bool *attempted) -> bool {
        const QRect bounded = raw.intersected(img.rect());
        if (bounded.isEmpty())
            return false;
        *attempted = true;
        const QImage crop = img.copy(bounded);
        QByteArray bytes;
        QBuffer buf(&bytes);
        buf.open(QIODevice::WriteOnly);
        crop.save(&buf, "JPEG", 92);
        return m_classifier->isClosed(bytes);
    };
    for (const DetectedFace &face : faces) {
        if (face.hasLandmarks) {
            const int side = std::max(8, int(std::lround(face.w * 0.32f)));
            const int half = side / 2;
            const QRect rightRect(int(std::lround(face.rightEyeX)) - half,
                                  int(std::lround(face.rightEyeY)) - half, side, side);
            const QRect leftRect(int(std::lround(face.leftEyeX)) - half,
                                 int(std::lround(face.leftEyeY)) - half, side, side);
            bool attempted = false;
            if (classifyCrop(rightRect, &attempted))
                return true;
            if (classifyCrop(leftRect, &attempted))
                return true;
            if (attempted)
                continue;
        }
        const int x = std::max(0, int(face.x));
        const int y = std::max(0, int(face.y));
        const int w = std::max(1, int(face.w));
        const int h = std::max(1, int(face.h));
        bool attempted = false;
        if (classifyCrop(QRect(x, y, w, h), &attempted))
            return true;
    }
    return false;
}

QByteArray EyeState::stageImage(const QByteArray &full) const
{
    return eyeStageImage(full);
}
