#pragma once

#include <QByteArray>
#include <QVector>

/// Brief 19 K2/K8. CLIP's own preprocessing, and only that. Pure: it decodes
/// bytes, it never opens a file and it knows nothing about ONNX Runtime, so it
/// runs under the client gate on a machine that has no ORT at all.
///
/// It lives here rather than inside OnnxScreenBackend.cpp on purpose. That file
/// is coverage-skipped by name, as the two ORT backends already in this tree
/// are, and everything put inside it stops being measured. What is left there
/// is a session and a tensor run; the arithmetic that decides what the model
/// sees is here, where a test can reach it.

/// One decoded still as CLIP wants it: `1 x 3 x side x side` floats,
/// channel-first, RGB, shortest side scaled to `side` and centre-cropped, then
/// (x/255 - mean) / stddev with CLIP's own constants.
///
/// Empty on every failure - unreadable bytes, a side that is not positive, an
/// image with no pixels. The caller must read an empty result as "could not
/// classify" and never as "nothing was found" (K3).
QVector<float> screenClipTensor(const QByteArray &image, int side);

/// Scale `vec` to unit length in place. False, and `vec` untouched, when there
/// is no usable magnitude to divide by: an empty vector, an all-zero vector, or
/// one carrying a NaN or an infinity. A cosine against a vector like that is
/// meaningless, and the one thing it must never do is come back as zero and
/// read as "no similarity to anything bad".
bool screenL2Normalize(QVector<float> &vec);
