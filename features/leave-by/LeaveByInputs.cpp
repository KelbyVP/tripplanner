#include "LeaveByInputs.h"

#include "LeaveByWalkPack.h"
#include "core/RepoTypes.h"

LeaveByInputs leaveByInputsFor(const DayRow *day, int bufferMin, const QString &mode,
                               const LeaveByWalkPack &pack)
{
    LeaveByInputs in;
    in.bufferMin = bufferMin;
    in.mode = mode;
    in.contingencyWalkMin = pack.contingencyWalkMin();
    in.contingencyTaxiMin = pack.contingencyTaxiMin();

    // Brief 10 K5. The repository already chose live, last-good or fixture; a
    // null day gives an all-default input, which the engine answers with no
    // leave-by rather than with a guess.
    if (day) {
        in.dayKind = day->kind;
        in.date = day->date;
        in.segmentTimeOffsetMin = day->segmentTimeOffsetMin;
        in.allAboardMin = day->allAboardMin;
        in.arrivalMin = day->arrivalMin;
        in.tender = day->tender;
        in.tenderBackMin = day->tenderBackMin;
        in.gangwayQueueMin = day->gangwayQueueMin;
        const WalkPackEntry entry = pack.lookup(day->portName);
        in.packHit = entry.hit;
        in.walkMin = entry.walkMin;
        in.taxiMin = entry.taxiMin;
        in.portAgent = entry.portAgent;
    }
    return in;
}
