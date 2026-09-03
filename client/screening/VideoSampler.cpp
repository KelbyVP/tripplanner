#include "screening/VideoSampler.h"

#include <algorithm>

QVector<int> VideoSampler::sampleTimesMs(int durationMs, const QVector<int> &sceneChangesMs)
{
    // Nothing to sample, and nothing sampled is held back rather than passed.
    if (durationMs < 0 || durationMs > kMaxDurationMs)
        return {};

    QVector<int> times;
    // The cadence, and the first frame with it: the walk starts at 0.
    for (int t = 0; t <= durationMs;
         t += (t < kCadenceTurnoverMs ? kEarlyStepMs : kLateStepMs)) {
        times.append(t);
    }
    // The last frame, whether or not the cadence reached it. A clip of 400 ms
    // or of 61 s would otherwise end unseen.
    times.append(durationMs);
    for (int change : sceneChangesMs) {
        if (change >= 0 && change <= durationMs)
            times.append(change);
    }

    std::sort(times.begin(), times.end());
    times.erase(std::unique(times.begin(), times.end()), times.end());
    return times;
}
