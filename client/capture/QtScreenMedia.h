#pragma once

#include "screening/FileScreenMedia.h"

/// Brief 19 PR 6, K9. The decode half of `IScreenMediaSource`: it hands the
/// screening service the frames of a clip at the times `VideoSampler` named.
///
/// It lives under `client/capture/` and not beside the rest of screening
/// because decoding links Qt Multimedia, and `tools/verify-ui.ps1` step 1d
/// allows Multimedia only under `client/capture/`, `client/qml/capture/` and
/// three named CMake files. Widening that allowlist for one screening file
/// would weaken the guard for every file after it; screening still owns the
/// seam, and capture owns the decode - which is the split that already exists
/// between `IScreenBackend` and the ONNX backend.
///
/// It is compiled into `TripPlannerApp` only, exactly as `QtMediaSource` and
/// `OnnxScreenBackend` are. `TripPlannerClient` must not link Qt6::Multimedia.
///
/// Everything it cannot do, it does by saying nothing, and saying nothing holds
/// a clip back (K3): a missing file, a container with no video, a decoder that
/// is not on this machine, and a seek that never lands are all no frames. There
/// is no answer this class can give that turns into a pass.
///
/// `bytes()` is inherited unchanged - reading a file is reading a file, and a
/// second copy of that read is how two paths start disagreeing about what an
/// unreadable file looks like.
class QtScreenMedia : public FileScreenMedia
{
public:
    QVector<QByteArray> frames(const QString &absolutePath,
                               const QVector<int> &timesMs) const override;
};
