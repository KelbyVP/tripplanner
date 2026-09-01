#include "memories/BannerPolicy.h"

bool BannerPolicy::shouldShow(const QDate &today, int pendingCount, const QDate &seenDay,
                              int seenCount) const
{
    if (pendingCount <= 0)
        return false;
    if (!today.isValid())
        return false;
    if (pendingCount <= seenCount)
        return false;
    if (seenDay.isValid() && seenDay == today)
        return false;
    return true;
}
