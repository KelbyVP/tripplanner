#include "capture/CaptureTakePark.h"

bool finishParkedTake(bool alreadyHarvested, bool stopIsParked)
{
    if (alreadyHarvested && !stopIsParked)
        return false;
    return true;
}
