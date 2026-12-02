#pragma once

#include "core/RepoTypes.h"

class IGroupFeed
{
public:
    virtual ~IGroupFeed() = default;

    /// Brief 14 K11, K15, K23. The opt-in group feed, or nothing at all.
    ///
    /// The optional is the distinction K11 rung 2 turns on, and it is not the
    /// same question as `listed`. Absent means there is no group channel here -
    /// an unconfigured build, or the design fixture - so the card may still
    /// paint the authored rows. Present with `listedKnown` false means a channel
    /// exists and has not answered yet, which is a reason to paint NOTHING.
    ///
    /// This is the seam the ViewModel depends on, and the only one: it names no
    /// channel and no transport, so Leave-by keeps its no-network guarantee
    /// while the live rows arrive through the interface it already had.
    virtual std::optional<GroupFeed> groupFeed() const = 0;

    /// Brief 14 K25. One tap. `slackMinutes` is a COPY of the number already on
    /// the screen and is absent on a day with no leave-by answer - never zero,
    /// which would read as a traveler with no minutes left.
    ///
    /// Returns nothing: the outcome is read back from shareOutcome() below,
    /// because a tap that reached the wire settles later than it returns, and
    /// two answers to one question would be two authorities on it.
    virtual void shareCheckin(const QString &status,
                              std::optional<int> slackMinutes) = 0;

    /// "" | off | denied | no-day | queued | refused | sent (K25). Empty until
    /// a tap has happened. A refusing repository still answers here, because
    /// K25's rule is that a tap never does nothing.
    virtual QString shareOutcome() const = 0;
};
