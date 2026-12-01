#include "VoyageStatsService.h"

#include "Geo.h"
#include "PortPack.h"

#include <QSet>
#include <cmath>

VoyageStats VoyageStatsService::calculateStats(const QVector<DayRow> &days) const
{
    VoyageStats stats;
    stats.voyageDurationDays = days.size();

    QSet<QString> uniqueCountries;
    double totalNm = 0.0;
    std::optional<PortCoord> prevCoord;
    QString prevPort;

    double minLon = 999.0;
    double maxLon = -999.0;

    for (const auto &day : days) {
        if (day.kind == QLatin1String("sea")) {
            ++stats.seaDaysCount;
        } else if (day.kind == QLatin1String("port")) {
            ++stats.portDaysCount;
        }

        const QString country = day.country.trimmed();
        if (!country.isEmpty() && country != QLatin1String("International waters")) {
            uniqueCountries.insert(country);
        }

        if (!day.portName.trimmed().isEmpty() && day.kind != QLatin1String("sea")) {
            const std::optional<PortCoord> coord = PortPack::coordFor(day.portName);
            if (coord) {
                if (coord->lon < minLon) {
                    minLon = coord->lon;
                    stats.mostWesternPort = day.portName;
                }
                if (coord->lon > maxLon) {
                    maxLon = coord->lon;
                    stats.mostEasternPort = day.portName;
                }

                if (prevCoord && prevPort != day.portName) {
                    double km = haversineKm(prevCoord->lat, prevCoord->lon, coord->lat, coord->lon, 6371.0);
                    totalNm += (km / 1.852);
                }
                prevCoord = coord;
                prevPort = day.portName;
            }
        }
    }

    stats.uniqueCountriesCount = uniqueCountries.size();
    stats.totalDistanceNauticalMiles = static_cast<int>(std::round(totalNm));

    return stats;
}
