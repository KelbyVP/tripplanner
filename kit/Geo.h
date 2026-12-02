#pragma once

#include <cmath>
#include <numbers>

/// Great-circle kilometres. Same formula as host/tools/walk-geo-lib.mjs
/// haversineKm: haversine, then asin, radius passed in because the pack and
/// the older call sites do not share one earth radius.
inline double haversineKm(double lat1, double lon1, double lat2, double lon2,
                          double radiusKm)
{
    constexpr double kDeg = std::numbers::pi / 180.0;
    const double rLat1 = lat1 * kDeg;
    const double rLat2 = lat2 * kDeg;
    const double dLat = (lat2 - lat1) * kDeg;
    const double dLon = (lon2 - lon1) * kDeg;
    const double h = std::sin(dLat / 2.0) * std::sin(dLat / 2.0)
        + std::cos(rLat1) * std::cos(rLat2) * std::sin(dLon / 2.0) * std::sin(dLon / 2.0);
    const double clamped = std::min(1.0, std::sqrt(h));
    return 2.0 * radiusKm * std::asin(clamped);
}
