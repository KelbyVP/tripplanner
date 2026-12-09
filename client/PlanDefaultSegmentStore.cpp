// PlanViewModel::defaultSegmentStore() lives in TripPlannerSkin beside
// TripGateViewModel, its first caller. TripGateViewModel (TripPlannerSkin) and ServerSession
// (TripPlannerNetwork) call it, and linking those libraries to
// TripPlannerPlan forms a target cycle through the QML module autogen
// dependencies. Defining the shared store here lets every caller link it
// without that cycle. Behavior is unchanged: one process-wide store.
#include "PlanViewModel.h"

SegmentCatalogStore *PlanViewModel::defaultSegmentStore()
{
    static SegmentCatalogStore store;
    return &store;
}
