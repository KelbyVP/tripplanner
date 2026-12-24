#pragma once

#include "../ITripRepository.h"
#include <QString>
#include <QVector>

struct VoyageStats {
    int totalDistanceNauticalMiles{0};
    int totalDistanceKilometers{0};
    int uniqueCountriesCount{0};
    int portDaysCount{0};
    int seaDaysCount{0};
    int driveDaysCount{0};
    int restDaysCount{0};
    int voyageDurationDays{0};
    bool isLandTrip{false};
    QString mostWesternPort;
    QString mostEasternPort;
};

class VoyageStatsService
{
public:
    VoyageStats calculateStats(const QVector<DayRow> &days) const;
};
