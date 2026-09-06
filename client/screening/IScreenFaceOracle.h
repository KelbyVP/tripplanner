#pragma once

#include "screening/ScreenPrompts.h"

#include <QByteArray>

/// Brief 19 K8. The face half of OtherChildren, as a seam.
///
/// The rule is an AND: the image looks like a child AND the Brief 15 face index
/// holds a face in it that matches nobody enrolled. The image half is CLIP's;
/// this is the other half, and it is a seam rather than a direct FaceIndex call
/// for the same reason IScreenBackend is - the screening service must be
/// testable without a model, an index or a photograph on disk.
///
/// Nobody has to install one. With no oracle the backend answers
/// ScreenFaceOracle::Absent and OtherChildren fires on the image alone, which
/// is the fail-closed direction (see the enum's own note).
class IScreenFaceOracle
{
public:
    virtual ~IScreenFaceOracle() = default;

    /// What the face index says about this still. Bytes only - no path, no file
    /// handle, no network, exactly as IScreenBackend::classify takes them.
    virtual ScreenFaceOracle answerFor(const QByteArray &image) const = 0;
};
