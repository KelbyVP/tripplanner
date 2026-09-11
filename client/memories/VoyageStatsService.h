#pragma once

#include "../ITripRepository.h"
#include <QString>
#include <QVector>

struct VoyageStats {
    int totalDistanceNauticalMiles{0};
    int uniqueCountriesCount{0};
    int portDaysCount{0};
    int seaDaysCount{0};
    int voyageDurationDays{0};
    QString mostWesternPort;
    QString mostEasternPort;
};

class VoyageStatsService
{
public:
    VoyageStats calculateStats(const QVector<DayRow> &days) const;
};
