#pragma once

#include "core/IFieldWriteQueue.h"
#include "core/IGroupFeed.h"
#include "core/IInTownFeed.h"
#include "core/IOccasionFeed.h"
#include "core/IPackingChecklist.h"
#include "core/ISyncStatus.h"
#include "core/ITripDays.h"
#include "core/TripRepositories.h"

/// ViewModels depend on this. It is the seven feeds together, so a screen that
/// already holds one repository keeps compiling, and a screen that wants one
/// feed takes that pointer out of TripRepositories.
class ITripRepository : public ITripDays,
                        public IOccasionFeed,
                        public ISyncStatus,
                        public IPackingChecklist,
                        public IFieldWriteQueue,
                        public IGroupFeed,
                        public IInTownFeed
{
public:
    ~ITripRepository() override = default;
};

inline TripRepositories TripRepositories::from(ITripRepository *repo)
{
    TripRepositories ports;
    ports.days = repo;
    ports.occasions = repo;
    ports.sync = repo;
    ports.packing = repo;
    ports.writes = repo;
    ports.group = repo;
    ports.inTown = repo;
    return ports;
}
