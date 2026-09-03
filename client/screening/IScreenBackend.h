#pragma once

#include "screening/ScreenVerdict.h"

#include <QByteArray>

/// Brief 19 K2. The classifier is a seam, not a class. This half is pure and
/// lives in Core; OnnxScreenBackend is app-target only, behind TP_HAS_ORT,
/// exactly as OnnxFaceBackend and OcecEyeBackend already are. Tests inject a
/// fake, and NullScreenBackend is the default that ships until PR 2 (K3).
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
};
