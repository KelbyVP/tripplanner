#pragma once

#include "screening/ScreenVerdict.h"

#include <QByteArray>

/// Brief 19 K2. The classifier is a seam, not a class. This half is pure and
/// lives in Core; OnnxScreenBackend is app-target only, behind TP_HAS_ORT and
/// TP_HAS_SCREEN_MODEL, exactly as OnnxFaceBackend and OcecEyeBackend already
/// are. Tests inject a fake.
///
/// PR 2 made OnnxScreenBackend the one app/main.cpp builds. NullScreenBackend
/// is not dead: it is the implementation that answers false and CannotClassify
/// with no build flags in it at all, which is what the pure tests in
/// client/tests need and what any new caller should reach for before it has a
/// model (K3).
///
/// A backend is handed bytes and never opens a file, exactly as FaceIndex is.
/// It reports what it saw and decides nothing: severity, worst-wins and the
/// Proposed / Held-back call all belong to ScreeningService (K5).
class IScreenBackend
{
public:
    virtual ~IScreenBackend() = default;

    /// True only when a real model is loaded and every category of K5 is
    /// reachable. Tier 0 alone is not ready (K7). No backend that answers false
    /// can produce a Proposed verdict, and the share control reads this (K4).
    virtual bool ready() const = 0;

    /// One decoded still. Bytes only - no path, no file handle, no network.
    virtual ScreenReading classify(const QByteArray &image) = 0;

    /// Brief 19 PR 6. Which classifier this is, for invalidating a verdict
    /// stored beside a capture. Empty by default, and empty is the fail-safe
    /// answer: an incomplete key is never trusted and never written, so a
    /// backend that does not answer re-screens every time - which is what every
    /// backend did before verdicts were persisted at all. It is not pure virtual
    /// for exactly that reason: forgetting it costs work, never correctness.
    virtual ScreenModelKey modelKey() const { return {}; }
};
