#include "FrameChrome.h"

namespace {

// app-spec 4.2 draws the trip and the day either side of a middle dot, the same
// separator the Ports list already uses.
const QChar kMiddleDot(0x00B7);

// Past this the exact number changes no decision and the numeral stops fitting
// the 24 dp box app-spec 2.6 gives an icon.
constexpr int kBadgeCeiling = 99;

} // namespace

FrameChromeRow composeFrameChrome(const FrameChromeInput &in)
{
    FrameChromeRow row;

    const QString ship = in.shipShortName.trimmed();
    if (!ship.isEmpty() && in.dayNumber > 0) {
        row.tripLine = ship + QLatin1Char(' ') + kMiddleDot + QLatin1Char(' ')
            + QStringLiteral("Day ") + QString::number(in.dayNumber);
        // Kelby 2026-09-22 trip gate: create/select stay reachable with one trip.
        // A list of one still opens New trip at the foot; the control is not useless.
        row.tripIsButton = in.tripCount >= 1;
    }

    row.scopeLabel = in.scopeLabel.trimmed();
    // The lock is a property of a chip, never a glyph on its own: app-spec 4.3
    // pairs it with the scope's one-word label.
    row.scopeLocked = in.scopePrivate && !row.scopeLabel.isEmpty();

    if (in.unreadCount > kBadgeCeiling)
        row.badgeText = QString::number(kBadgeCeiling) + QLatin1Char('+');
    else if (in.unreadCount > 0)
        row.badgeText = QString::number(in.unreadCount);

    // app-spec 5.2: the strip is present only when the state is not synced.
    row.statusLine = in.syncLine.trimmed();
    row.statusVisible = !row.statusLine.isEmpty();

    return row;
}
