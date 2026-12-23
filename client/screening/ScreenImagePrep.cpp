#include "screening/ScreenImagePrep.h"

#include "faces/UprightImage.h"

#include <QImage>

#include <cmath>

namespace {

// CLIP's preprocessing constants. They belong to the weights, not to us, and
// app/tools/make-screen-fixtures.py carries the same three pairs so the
// recorded fixture embeddings and the shipped path see the same pixels.
constexpr float kMean[3] = {0.48145466f, 0.4578275f, 0.40821073f};
constexpr float kStd[3] = {0.26862954f, 0.26130258f, 0.27577711f};

} // namespace

QVector<float> screenClipTensor(const QByteArray &image, int side)
{
    if (side <= 0 || image.isEmpty())
        return {};
    QImage decoded = decodeUprightImage(image);
    if (decoded.isNull() || decoded.width() <= 0 || decoded.height() <= 0)
        return {};

    // Shortest side to `side`, then centre crop. Squashing the whole frame into
    // a square instead would change every aspect ratio the model was trained
    // on, and a document photographed in portrait is exactly the shape that
    // would suffer for it.
    const qreal scale = qreal(side) / qreal(qMin(decoded.width(), decoded.height()));
    const int width = qMax(side, int(qRound(decoded.width() * scale)));
    const int height = qMax(side, int(qRound(decoded.height() * scale)));
    decoded = decoded.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                  .copy((width - side) / 2, (height - side) / 2, side, side)
                  .convertToFormat(QImage::Format_RGB888);
    if (decoded.width() != side || decoded.height() != side)
        return {};

    const int plane = side * side;
    QVector<float> tensor(3 * plane, 0.0f);
    for (int y = 0; y < side; ++y) {
        const uchar *line = decoded.constScanLine(y);
        for (int x = 0; x < side; ++x) {
            const int index = y * side + x;
            for (int channel = 0; channel < 3; ++channel) {
                const float value = float(line[x * 3 + channel]) / 255.0f;
                tensor[channel * plane + index] = (value - kMean[channel]) / kStd[channel];
            }
        }
    }
    return tensor;
}

bool screenL2Normalize(QVector<float> &vec)
{
    if (vec.isEmpty())
        return false;
    double sum = 0.0;
    for (float value : vec) {
        if (!std::isfinite(value))
            return false;
        sum += double(value) * double(value);
    }
    const double norm = std::sqrt(sum);
    if (!(norm > 0.0) || !std::isfinite(norm))
        return false;
    for (float &value : vec)
        value = float(double(value) / norm);
    return true;
}
