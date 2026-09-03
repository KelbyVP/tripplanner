#pragma once

#include "screening/IScreenBackend.h"
#include "screening/MetadataScreenRule.h"
#include "screening/Tier0Screen.h"

#include <QByteArray>

/// Brief 19 K5. Pure. Owns the seven categories, the severity order and the
/// worst-wins rule. It never opens a file, never touches the network, and never
/// runs on the capture path (K11) - it runs at promotion time, on the set the
/// traveler is about to share.
class ScreeningService
{
public:
    explicit ScreeningService(IScreenBackend &backend);

    /// Brief 19 K6/K7. The metadata and OCEC rules, or nothing. Optional and
    /// deliberately not part of readiness: Tier 0 adds reasons to items that
    /// are held back and can never move one the other way.
    void setTier0(const Tier0Screen *tier0);

    /// Mirrors the backend, and only the backend. Tier 0 is not consulted here
    /// and must never be: it sees two of the seven categories, so it cannot
    /// make the statement Proposed makes (K7). `Share this day with the trip`
    /// reads this (K4).
    bool ready() const;

    /// Screen one still with no metadata read. Tier 0's eye rule still runs on
    /// the bytes; its screenshot rule needs a header nobody read, so it cannot
    /// fire, which is the safe direction for a caller that skipped the read.
    ScreenVerdict screen(const QByteArray &image) const;

    /// Screen one still. The backend is asked even when it is not ready, so a
    /// Tier-0 finding still names a reason (K6); readiness gates Proposed,
    /// never detection (K7).
    ScreenVerdict screen(const QByteArray &image, const ScreenMetadata &meta) const;

    /// The whole rule, with no backend in it. Proposed requires all three: the
    /// backend was ready, it classified the item, and nothing fired. Every
    /// other path in the product holds back (K3).
    static ScreenVerdict verdictFrom(const ScreenReading &reading, bool backendReady);

private:
    IScreenBackend &m_backend;
    const Tier0Screen *m_tier0{nullptr};
};
