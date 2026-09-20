#include "InTownFit.h"
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {

constexpr double EARTH_RADIUS_KM = 6371.0088;
constexpr double ROUTE_FACTOR = 1.3;
constexpr double WALK_SPEED_KMH = 4.5;
constexpr double TAXI_SPEED_KMH = 25.0;
constexpr int TAXI_OVERHEAD_MIN = 4;

double deg2rad(double deg)
{
    return deg * (M_PI / 180.0);
}

double haversineKm(double lat1, double lon1, double lat2, double lon2)
{
    const double dLat = deg2rad(lat2 - lat1);
    const double dLon = deg2rad(lon2 - lon1);
    const double rLat1 = deg2rad(lat1);
    const double rLat2 = deg2rad(lat2);

    const double a = std::sin(dLat / 2.0) * std::sin(dLat / 2.0)
        + std::cos(rLat1) * std::cos(rLat2) * std::sin(dLon / 2.0) * std::sin(dLon / 2.0);
    const double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
    return EARTH_RADIUS_KM * c;
}

} // namespace

QVector<PlaceWindow> groupInTownWindows(const QVector<InTownDay> &days)
{
    QVector<PlaceWindow> windows;
    PlaceWindow currentWindow;

    for (const auto &day : days) {
        const bool eligible = (!day.isMoving && day.spendsLocalCash && !day.placeName.isEmpty());

        if (eligible) {
            if (currentWindow.days.isEmpty()) {
                currentWindow.placeName = day.placeName;
                currentWindow.country = day.country;
                currentWindow.days.append(day);
            } else if (currentWindow.placeName == day.placeName && currentWindow.country == day.country) {
                currentWindow.days.append(day);
            } else {
                // Different place or country: finish previous window and start new
                currentWindow.id = currentWindow.placeName + QStringLiteral("_") + currentWindow.country + QStringLiteral("_") + currentWindow.days.first().date.toString(QStringLiteral("yyyyMMdd"));
                windows.append(currentWindow);

                currentWindow = PlaceWindow();
                currentWindow.placeName = day.placeName;
                currentWindow.country = day.country;
                currentWindow.days.append(day);
            }
        } else {
            // Sea day or transit day breaks the run (K23)
            if (!currentWindow.days.isEmpty()) {
                currentWindow.id = currentWindow.placeName + QStringLiteral("_") + currentWindow.country + QStringLiteral("_") + currentWindow.days.first().date.toString(QStringLiteral("yyyyMMdd"));
                windows.append(currentWindow);
                currentWindow = PlaceWindow();
            }
        }
    }

    if (!currentWindow.days.isEmpty()) {
        currentWindow.id = currentWindow.placeName + QStringLiteral("_") + currentWindow.country + QStringLiteral("_") + currentWindow.days.first().date.toString(QStringLiteral("yyyyMMdd"));
        windows.append(currentWindow);
    }

    return windows;
}

int inTownTravelMin(double fromLat, double fromLon, double toLat, double toLon)
{
    if (std::abs(fromLat - toLat) < 1e-6 && std::abs(fromLon - toLon) < 1e-6) {
        return 0;
    }

    const double greatCircleKm = haversineKm(fromLat, fromLon, toLat, toLon);
    // K18: route_km = round(great_circle_km * 1.3, 2)
    const double routeKm = std::round(greatCircleKm * ROUTE_FACTOR * 100.0) / 100.0;

    const int walkMin = static_cast<int>(std::ceil(routeKm / WALK_SPEED_KMH * 60.0));
    const int taxiMin = static_cast<int>(std::ceil(routeKm / TAXI_SPEED_KMH * 60.0)) + TAXI_OVERHEAD_MIN;

    // Mode switch: walk if walk minutes <= 15, else taxi
    return (walkMin <= 15) ? walkMin : taxiMin;
}

InTownFitResult inTownFitsDeadline(const InTownFitInput &input)
{
    InTownFitResult res;
    if (input.overrideReturnTravelMin.has_value()) {
        res.returnTravelMin = input.overrideReturnTravelMin.value();
    } else {
        res.returnTravelMin = inTownTravelMin(input.fromLat, input.fromLon, input.originLat, input.originLon);
    }

    const int tenderCost = input.tender ? input.tenderBackMin : 0;
    res.backMin = input.lastEndMin + res.returnTravelMin + tenderCost + input.gangwayQueueMin + input.bufferMin + input.planningMarginMin;
    res.fits = (res.backMin <= input.deadlineMin);
    res.slackMin = input.deadlineMin - res.backMin;
    return res;
}

bool inTownMealEligible(int walkMin, int taxiMin)
{
    // K42: Eligible iff walk <= 12 min OR taxi <= 8 min (Finding 4 resolution)
    return (walkMin <= 12) || (taxiMin <= 8);
}

QString inTownAshore(const PlaceWindow &w, std::optional<int> townWalkMin, int bufferMin)
{
    if (w.days.isEmpty()) {
        return {};
    }

    if (w.days.size() > 1) {
        return QString::number(w.days.size()) + QStringLiteral(" days");
    }

    const auto &day = w.days.first();
    if (day.hasDepartureDeadline) {
        // Port-call day: missing townWalkMin -> no numeral (K43a)
        if (!townWalkMin.has_value()) {
            return {};
        }

        const int durationMin = day.allAboardMin - day.arrivalMin - (2 * townWalkMin.value()) - bufferMin;
        if (durationMin <= 0) {
            return {};
        }

        const int hours = durationMin / 60;
        const int mins = durationMin % 60;
        if (mins == 0) {
            return QString::number(hours) + QStringLiteral(" h");
        }
        return QString::number(hours) + QStringLiteral(" h ") + QString::number(mins) + QStringLiteral(" m");
    }

    // Single-day stay: stayEnd - stayStart (default 12 h)
    const int stayMin = w.stayEndMin - w.stayStartMin;
    const int hours = stayMin / 60;
    return QString::number(hours) + QStringLiteral(" h");
}
