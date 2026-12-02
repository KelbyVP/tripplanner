#include "VoyageStatsService.h"
#include "Geo.h"
#include <cmath>
#include <QSet>

namespace {

struct GeoCoord {
    double lat;
    double lon;
};

std::optional<GeoCoord> portCoord(const QString &portName)
{
    if (portName.contains(QLatin1String("New York"), Qt::CaseInsensitive)) return GeoCoord{40.7128, -74.0060};
    if (portName.contains(QLatin1String("Halifax"), Qt::CaseInsensitive)) return GeoCoord{44.6379, -63.5646};
    if (portName.contains(QLatin1String("Sydney"), Qt::CaseInsensitive)) return GeoCoord{46.1421, -60.2007};
    if (portName.contains(QLatin1String("Ponta Delgada"), Qt::CaseInsensitive)) return GeoCoord{37.7383, -25.6618};
    if (portName.contains(QLatin1String("Madeira"), Qt::CaseInsensitive) || portName.contains(QLatin1String("Funchal"), Qt::CaseInsensitive)) return GeoCoord{32.6423, -16.9105};
    if (portName.contains(QLatin1String("Gibraltar"), Qt::CaseInsensitive)) return GeoCoord{36.1476, -5.3658};
    if (portName.contains(QLatin1String("Motril"), Qt::CaseInsensitive)) return GeoCoord{36.7150, -3.5180};
    if (portName.contains(QLatin1String("Melilla"), Qt::CaseInsensitive)) return GeoCoord{35.2947, -2.9285};
    if (portName.contains(QLatin1String("Ibiza"), Qt::CaseInsensitive)) return GeoCoord{38.9083, 1.4515};
    if (portName.contains(QLatin1String("Palma"), Qt::CaseInsensitive)) return GeoCoord{39.5546, 2.6288};
    if (portName.contains(QLatin1String("Barcelona"), Qt::CaseInsensitive)) return GeoCoord{41.3700, 2.1800};
    return std::nullopt;
}

} // namespace

VoyageStats VoyageStatsService::calculateStats(const QVector<DayRow> &days) const
{
    VoyageStats stats;
    stats.voyageDurationDays = days.size();

    QSet<QString> uniqueCountries;
    double totalNm = 0.0;
    std::optional<GeoCoord> prevCoord;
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
            auto coord = portCoord(day.portName);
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
