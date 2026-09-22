#pragma once

#include <QString>

// TDD 01 6.4.13, step 3.10, gap S22. app-spec 4.2's persistent frame, composed
// once, pure. Every rule here is a refusal to invent: an absent ship paints no
// trip line, an absent scope paints no chip, a zero count paints no bell, and a
// synced day paints no status strip.

/// Everything the frame is told. Nothing else reaches it.
struct FrameChromeInput {
    QString shipShortName;
    int dayNumber{0};
    /// app-spec 4.2 counted ≥2; Kelby 2026-09-22 keeps create/select reachable at ≥1.
    int tripCount{1};
    QString scopeLabel;
    bool scopePrivate{false};
    /// Already composed by SyncChip. Empty means synced.
    QString syncLine;
    int unreadCount{0};
};

/// Everything the frame paints.
struct FrameChromeRow {
    QString tripLine;
    bool tripIsButton{false};
    QString scopeLabel;
    bool scopeLocked{false};
    QString badgeText;
    QString statusLine;
    bool statusVisible{false};
};

FrameChromeRow composeFrameChrome(const FrameChromeInput &in);
