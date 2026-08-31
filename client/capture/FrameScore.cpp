#include "capture/FrameScore.h"

#include <cmath>

double laplacianVariance(const QImage &thumb)
{
    if (thumb.isNull() || thumb.width() < 3 || thumb.height() < 3)
        return 0.0;
    const QImage g = thumb.convertToFormat(QImage::Format_Grayscale8);
    const int w = g.width();
    const int h = g.height();
    QVector<double> vals;
    vals.reserve((w - 2) * (h - 2));
    auto pix = [&](int x, int y) { return double(qGray(g.pixel(x, y))); };
    double sum = 0;
    for (int y = 1; y < h - 1; ++y) {
        for (int x = 1; x < w - 1; ++x) {
            const double v = pix(x, y - 1) + pix(x - 1, y) + pix(x + 1, y)
                + pix(x, y + 1) - 4.0 * pix(x, y);
            vals.append(v);
            sum += v;
        }
    }
    const double mean = sum / double(vals.size());
    double acc = 0;
    for (double v : vals)
        acc += (v - mean) * (v - mean);
    return acc / double(vals.size());
}

FrameSuggestion suggestFrames(const QVector<FrameScoreInput> &frames)
{
    FrameSuggestion out;
    if (frames.isEmpty())
        return out;
    int best = 0;
    for (int i = 0; i < frames.size(); ++i) {
        out.listedIds.append(frames.at(i).id);
        const FrameScoreInput &a = frames.at(best);
        const FrameScoreInput &b = frames.at(i);
        bool better = false;
        if (a.closedEye && !b.closedEye)
            better = true;
        else if (a.closedEye == b.closedEye) {
            if (b.laplacian > a.laplacian)
                better = true;
            else if (b.laplacian == a.laplacian) {
                if (b.bytes > a.bytes)
                    better = true;
                else if (b.bytes == a.bytes && b.instant > a.instant)
                    better = true;
            }
        }
        if (better)
            best = i;
    }
    out.suggestedId = frames.at(best).id;
    return out;
}
