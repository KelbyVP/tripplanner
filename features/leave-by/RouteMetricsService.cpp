#include "RouteMetricsService.h"
#include "Geo.h"
#include <cmath>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QChar>

RouteMetricsService::RouteMetricsService(QObject *parent) : QObject(parent) {
}

double RouteMetricsService::haversineDistance(double lat1, double lon1, double lat2, double lon2) {
    return haversineKm(lat1, lon1, lat2, lon2, 6371.0);
}

int RouteMetricsService::estimateWalkDuration(double routeKm, double walkingSpeedKmh) {
    if (walkingSpeedKmh <= 0) return 0;
    return std::round((routeKm / walkingSpeedKmh) * 60.0);
}

int RouteMetricsService::estimateTaxiDuration(double routeKm, double taxiSpeedKmh, int taxiRankOverheadMin) {
    if (taxiSpeedKmh <= 0) return taxiRankOverheadMin;
    return std::round((routeKm / taxiSpeedKmh) * 60.0) + taxiRankOverheadMin;
}

QString RouteMetricsService::formatTravelComparison(int walkMin, double routeKm, int taxiMin) {
    return QString("%1 min walk (%2 km) %3 %4 min taxi")
        .arg(walkMin)
        .arg(QString::number(routeKm, 'f', 1))
        .arg(QChar(0x00B7))
        .arg(taxiMin);
}

void RouteMetricsService::loadManifest(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open manifest:" << filePath;
        return;
    }
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (doc.isObject()) {
        QJsonObject root = doc.object();
        if (root.contains("by_port")) {
            m_portData = root["by_port"].toObject().toVariantMap();
        } else {
            // fallback if it's directly the port map
            m_portData = root.toVariantMap();
        }
    }
}

QVariantMap RouteMetricsService::getPortMetrics(const QString& portName) const {
    return m_portData.value(portName).toMap();
}
