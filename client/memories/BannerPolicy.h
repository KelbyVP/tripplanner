#pragma once

#include <QDate>

/// Brief 18 K29. Pure: at most once per calendar day, and only when the
/// pending count grew. Dismiss writes the current count, so the snooze ends
/// when new items arrive, not at the next launch.
class BannerPolicy
{
public:
    bool shouldShow(const QDate &today, int pendingCount, const QDate &seenDay,
                     int seenCount) const;
};
