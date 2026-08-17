#include "FrameScore.h"

#include <algorithm>
#include <QtMath>

double FrameScore::laplacianVariance(const QImage &thumb)
{
    if (thumb.isNull() || thumb.width() < 3 || thumb.height() < 3)
        return 0;
    const QImage g = thumb.convertToFormat(QImage::Format_Grayscale8);
    double sum = 0;
    double sum2 = 0;
    int n = 0;
    for (int y = 1; y < g.height() - 1; ++y) {
        const uchar *row = g.constScanLine(y);
        const uchar *up = g.constScanLine(y - 1);
        const uchar *down = g.constScanLine(y + 1);
        for (int x = 1; x < g.width() - 1; ++x) {
            const int lap = int(row[x]) * 4 - int(up[x]) - int(down[x]) - int(row[x - 1])
                - int(row[x + 1]);
            sum += lap;
            sum2 += double(lap) * double(lap);
            ++n;
        }
    }
    const double mean = sum / n;
    return sum2 / n - mean * mean;
}

QString FrameScore::suggest(QVector<ScoredFrame> frames)
{
    if (frames.isEmpty())
        return {};
    std::sort(frames.begin(), frames.end(), [](const ScoredFrame &a, const ScoredFrame &b) {
        if (a.closedEye != b.closedEye)
            return !a.closedEye && b.closedEye;
        if (!qFuzzyCompare(a.laplacian + 1.0, b.laplacian + 1.0))
            return a.laplacian > b.laplacian;
        if (a.bytes != b.bytes)
            return a.bytes > b.bytes;
        return a.instant > b.instant;
    });
    return frames.first().id;
}
