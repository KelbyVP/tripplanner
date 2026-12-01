#pragma once

#include "core/IFieldWriteQueue.h"
#include "core/IGroupFeed.h"
#include "core/IInTownFeed.h"
#include "core/IOccasionFeed.h"
#include "core/IPackingChecklist.h"
#include "core/ISyncStatus.h"
#include "core/ITripDays.h"

/// The seven feeds a screen may hold. A ViewModel takes the one it paints.
struct TripRepositories {
    ITripDays *days{nullptr};
    IOccasionFeed *occasions{nullptr};
    ISyncStatus *sync{nullptr};
    IPackingChecklist *packing{nullptr};
    IFieldWriteQueue *writes{nullptr};
    IGroupFeed *group{nullptr};
    IInTownFeed *inTown{nullptr};

    static TripRepositories from(class ITripRepository *repo);
};
