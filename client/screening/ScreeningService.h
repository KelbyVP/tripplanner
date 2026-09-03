#pragma once

#include "screening/IScreenBackend.h"

#include <QByteArray>

/// Brief 19 K5. Pure. Owns the seven categories, the severity order and the
/// worst-wins rule. It never opens a file, never touches the network, and never
/// runs on the capture path (K11) - it runs at promotion time, on the set the
/// traveler is about to share.
class ScreeningService
{
public:
    explicit ScreeningService(IScreenBackend &backend);

    /// Mirrors the backend. `Share this day with the trip` reads this (K4).
    bool ready() const;

    /// Screen one still. The backend is asked even when it is not ready, so a
    /// Tier-0 backend's findings still name a reason (K6); readiness gates
    /// Proposed, never detection (K7).
    ScreenVerdict screen(const QByteArray &image) const;

    /// The whole rule, with no backend in it. Proposed requires all three: the
    /// backend was ready, it classified the item, and nothing fired. Every
    /// other path in the product holds back (K3).
    static ScreenVerdict verdictFrom(const ScreenReading &reading, bool backendReady);

private:
    IScreenBackend &m_backend;
};
