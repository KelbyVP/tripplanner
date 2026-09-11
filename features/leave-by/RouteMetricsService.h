#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

class RouteMetricsService : public QObject {
    Q_OBJECT
public:
    explicit RouteMetricsService(QObject *parent = nullptr);

    // Calculate Haversine great-circle distance between any two lat/lon coordinates in kilometers
    Q_INVOKABLE static double haversineDistance(double lat1, double lon1, double lat2, double lon2);

    // Estimated walk duration in minutes given route km and walking speed (default 4.5 km/h)
    Q_INVOKABLE static int estimateWalkDuration(double routeKm, double walkingSpeedKmh = 4.5);

    // Estimated taxi duration in minutes given route km, taxi speed (default 25 km/h), and taxi rank overhead (default 4 min)
    Q_INVOKABLE static int estimateTaxiDuration(double routeKm, double taxiSpeedKmh = 25.0, int taxiRankOverheadMin = 4);

    // Formatted walk/taxi travel comparison string: e.g. "17 min walk (1.6 km) - 8 min taxi"
    Q_INVOKABLE static QString formatTravelComparison(int walkMin, double routeKm, int taxiMin);

    // Connects with walk_manifest.json entries for port lookups.
    Q_INVOKABLE QVariantMap getPortMetrics(const QString& portName) const;
    void loadManifest(const QString& filePath);

private:
    QVariantMap m_portData;
};
