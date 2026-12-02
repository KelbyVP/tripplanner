#include "SyncChip.h"

#include "ChannelState.h"

#include <QChar>
#include <QLatin1Char>
#include <QLatin1String>

namespace {

// app-spec 5.2 glyphs and the journal separator, written as code points so this
// file stays ASCII and no compiler codepage guess can change what is painted.
const QChar kOfflineGlyph(0x26C5); // sun behind cloud
const QChar kFailedGlyph(0x26A0);  // warning sign
const QChar kMiddleDot(0x00B7);

/// The one place a sync state becomes a glyph. Both channels answer through it,
/// so the day list and the diary can never disagree about what a stale screen
/// looks like.
QString glyphFor(SyncState state)
{
    switch (state) {
    case SyncState::Offline:
        return QString(kOfflineGlyph) + QLatin1String(" off");
    case SyncState::Failed:
        return QString(kFailedGlyph);
    case SyncState::Idle:
    case SyncState::Checking:
    case SyncState::Ready:
        break;
    }
    return QString(); // nothing to report; the strip stays absent
}

/// Brief 11 K4: the diary's own chip input. Only an answer the repository could
/// not complete speaks. `empty` is an answered day with no rows, not a fault, and
/// `checking` has not failed yet - reporting either would teach the traveler to
/// ignore the chip on the day it matters.
SyncState diaryState(const QString &name)
{
    const SyncState parsed = ChannelState::fromString(name);
    if (parsed == SyncState::Offline || parsed == SyncState::Failed)
        return parsed;
    return SyncState::Ready;
}

} // namespace

QString SyncChip::compose(SyncState state, const QString &occasionState, int queued)
{
    // Brief 11 K4: one chip serves both channels. The day list speaks first
    // because a calendar it could not refresh makes every row on screen stale;
    // when it is happy, the diary still gets to say the itinerary is.
    QString glyph = glyphFor(state);
    if (glyph.isEmpty())
        glyph = glyphFor(diaryState(occasionState));
    if (glyph.isEmpty())
        return QString();
    // app-spec 5.2 pairs the glyph with the queued-change count. The channel is
    // read-only (Brief 10 K3), so there is usually nothing to count and the
    // number is dropped rather than painted as a zero.
    if (queued > 0)
        glyph += QLatin1Char(' ') + QString(kMiddleDot) + QLatin1Char(' ')
            + QString::number(queued);
    return glyph;
}
