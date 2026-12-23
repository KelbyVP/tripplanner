#include "VoyageStatsService.h"

#include "Geo.h"
#include "PortPack.h"

#include <QSet>
#include <cmath>

namespace {

struct LandWaypoint {
    const char *name;
    double lat;
    double lon;
};

constexpr LandWaypoint kLandWaypoints[] = {
    {"Chicago", 41.8781, -87.6298},
    {"Sioux Falls", 43.5446, -96.7311},
    {"I-90 west", 43.5446, -96.7311},
    {"Billings", 45.7833, -108.5007},
    {"Bozeman", 45.6770, -111.0429},
    {"Fernie", 49.5040, -115.0631},
    {"Highway 3", 49.5040, -115.0631},
    {"Banff", 51.1784, -115.5708},
    {"Highway 1", 51.2695, -118.1956},
    {"Calgary", 51.0447, -114.0719},
    {"Vancouver", 49.2827, -123.1207},
    {"Seattle", 47.6062, -122.3321},
    {"Portland", 45.5152, -122.6784},
    {"San Francisco", 37.7749, -122.4194},
    {"Los Angeles", 34.0522, -118.2437},
    {"Las Vegas", 36.1699, -115.1398},
    {"Salt Lake City", 40.7608, -111.8910},
    {"Denver", 39.7392, -104.9903},
};

std::optional<PortCoord> landCoordFor(const QString &placeName)
{
    const QString trimmed = placeName.trimmed();
    if (trimmed.isEmpty())
        return std::nullopt;
    for (const LandWaypoint &wp : kLandWaypoints) {
        const QString token = QString::fromLatin1(wp.name);
        if (trimmed.contains(token, Qt::CaseInsensitive))
            return PortCoord{wp.lat, wp.lon};
    }
    return std::nullopt;
}

} // namespace

VoyageStats VoyageStatsService::calculateStats(const QVector<DayRow> &days) const
{
    VoyageStats stats;
    stats.voyageDurationDays = days.size();

    QSet<QString> uniqueCountries;
    double totalNm = 0.0;
    double totalKm = 0.0;
    std::optional<PortCoord> prevCoord;
    QString prevPort;

    double minLon = 999.0;
    double maxLon = -999.0;

    for (const auto &day : days) {
        if (day.kind == QLatin1String("sea")) {
            ++stats.seaDaysCount;
        } else if (day.kind == QLatin1String("port")) {
            ++stats.portDaysCount;
        } else if (day.kind == QLatin1String("drive")) {
            ++stats.driveDaysCount;
        } else if (day.kind == QLatin1String("rest")) {
            ++stats.restDaysCount;
        }

        const QString country = day.country.trimmed();
        if (!country.isEmpty() && country != QLatin1String("International waters")) {
            uniqueCountries.insert(country);
        }

        const QString place = day.portName.trimmed();
        if (!place.isEmpty() && day.kind != QLatin1String("sea")) {
            std::optional<PortCoord> coord = PortPack::coordFor(place);
            if (!coord && (day.kind == QLatin1String("drive")
                           || day.kind == QLatin1String("rest"))) {
                coord = landCoordFor(place);
            }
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
                    const double km = haversineKm(prevCoord->lat, prevCoord->lon,
                                                  coord->lat, coord->lon, 6371.0);
                    totalKm += km;
                    totalNm += (km / 1.852);
                }
                prevCoord = coord;
                prevPort = day.portName;
            }
        }
    }

    stats.isLandTrip = (stats.driveDaysCount > 0 || stats.restDaysCount > 0)
        && stats.portDaysCount == 0 && stats.seaDaysCount == 0;
    stats.uniqueCountriesCount = uniqueCountries.size();
    stats.totalDistanceKilometers = static_cast<int>(std::round(totalKm));
    stats.totalDistanceNauticalMiles = static_cast<int>(std::round(totalNm));

    return stats;
}
