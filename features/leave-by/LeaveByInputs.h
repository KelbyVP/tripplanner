#pragma once

#include "LeaveByTypes.h"

struct DayRow;
class LeaveByWalkPack;
class LocationSource;

/// Fills LeaveByInputs from the visible day, the shipped walk pack, optional
/// live GPS coordinates, and PortAgentDirectory fallback.
LeaveByInputs leaveByInputsFor(const DayRow *day, int bufferMin, const QString &mode,
                               const LeaveByWalkPack &pack,
                               const LocationSource *location = nullptr);
