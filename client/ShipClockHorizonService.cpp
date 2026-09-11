#include "ShipClockHorizonService.h"
#include <cmath>

ClockChangeAdvisory ShipClockHorizonService::checkTonight(const QVector<DayRow>& days, QDate today)
{
    ClockChangeAdvisory advisory;
    advisory.date = today;
    advisory.deltaMinutes = 0;
    advisory.message = "No clock change tonight";

    for (int i = 0; i < days.size() - 1; ++i) {
        if (days[i].date == today) {
            std::optional<int> todayOffset = days[i].segmentTimeOffsetMin;
            std::optional<int> tomorrowOffset = days[i+1].segmentTimeOffsetMin;
            
            if (todayOffset && tomorrowOffset) {
                int delta = tomorrowOffset.value() - todayOffset.value();
                advisory.deltaMinutes = delta;
                
                if (delta > 0) {
                    int hours = delta / 60;
                    if (hours == 1) {
                        advisory.message = "Clocks spring forward 1 hour tonight";
                    } else {
                        advisory.message = QString("Clocks spring forward %1 hours tonight").arg(hours);
                    }
                } else if (delta < 0) {
                    int hours = std::abs(delta) / 60;
                    if (hours == 1) {
                        advisory.message = "Clocks fall back 1 hour tonight at 02:00";
                    } else {
                        advisory.message = QString("Clocks fall back %1 hours tonight at 02:00").arg(hours);
                    }
                }
            }
            break;
        }
    }
    
    return advisory;
}

QVector<ClockChangeAdvisory> ShipClockHorizonService::allChanges(const QVector<DayRow>& days)
{
    QVector<ClockChangeAdvisory> changes;
    for (int i = 0; i < days.size() - 1; ++i) {
        ClockChangeAdvisory adv = checkTonight(days, days[i].date);
        if (adv.deltaMinutes != 0) {
            changes.append(adv);
        }
    }
    return changes;
}

ClockChangeAdvisory ShipClockHorizonService::checkTonight(const ITripRepository& repo)
{
    const DayRow* visibleDay = repo.visibleDay();
    if (!visibleDay) {
        return {QDate(), 0, "No clock change tonight"};
    }
    return checkTonight(repo.days(), visibleDay->date);
}
