#pragma once

#include "LeaveByTypes.h"

#include <QDateTime>
#include <QString>

class ITripRepository;
class LeaveByCache;
class LeaveByNotifier;
class LocationSource;

/// Computes one leave-by snapshot, writes the last-good cache, and asks the
/// notifier to line the alarm up with that answer.
class LeaveByService
{
public:
    static LeaveBySnapshot compute(ITripRepository *repo,
                                   LeaveByCache &cache,
                                   LeaveByNotifier &notifier,
                                   int bufferMin,
                                   const QString &mode,
                                   bool demoActive,
                                   const QDateTime &nowUtc,
                                   const QDateTime &nowLocal,
                                   QString &lastWrittenHash,
                                   const LocationSource *location = nullptr);
};
