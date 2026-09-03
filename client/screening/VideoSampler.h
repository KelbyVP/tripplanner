#pragma once

#include <QVector>

/// Brief 19 K9, quoted from Brief 15 K10: sample every 1 s up to 60 s, every
/// 2 s after, plus the first frame, the last frame, and each scene change. The
/// worst frame decides the clip, and that half is
/// `ScreeningService::worstOf` - the sampler names times and judges nothing.
///
/// Pure, and pure on purpose (K1). It computes timestamps from a duration and a
/// scene-change list: it decodes no video, opens no file, and links no
/// Multimedia. Decoding, if it ever exists, is an app-target concern exactly as
/// the ONNX backends are. K11 keeps it off the capture path - a caller reaches
/// it at promotion time, on the set being shared.
class VideoSampler
{
public:
    /// Every second, until the cadence turns over.
    static constexpr int kEarlyStepMs = 1000;
    /// Every two seconds, from the turnover to the end.
    static constexpr int kLateStepMs = 2000;
    /// Where the step doubles. 60 s is sampled by the early cadence; 62 s is
    /// the first late sample, so 61 s is reached only by being the last frame.
    static constexpr int kCadenceTurnoverMs = 60000;
    /// Four hours. Longer than any clip this app records, so a duration past it
    /// is a bad number rather than a video, and a bad number samples nothing.
    static constexpr int kMaxDurationMs = 4 * 60 * 60 * 1000;

    /// The times to decode, ascending and unique. A time appears once however
    /// many rules named it: a scene change that lands on a cadence sample, on
    /// the first frame or on the last frame is already in the set.
    ///
    /// A scene change outside `[0, durationMs]` is dropped, not clamped -
    /// clamping would decode one frame twice and claim the clip was read at a
    /// time it never had. A duration below zero or above `kMaxDurationMs`
    /// samples nothing at all, and an empty frame set holds back (K3), so the
    /// refusal fails closed.
    static QVector<int> sampleTimesMs(int durationMs,
                                      const QVector<int> &sceneChangesMs = {});
};
