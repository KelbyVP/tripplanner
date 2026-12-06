#pragma once

#include "LeaveByTypes.h"

struct DayRow;
class LeaveByWalkPack;

/// Fills LeaveByInputs from the visible day and the shipped walk pack.
/// The struct itself lives in kit so the cache can store it.
LeaveByInputs leaveByInputsFor(const DayRow *day, int bufferMin, const QString &mode,
                               const LeaveByWalkPack &pack);
