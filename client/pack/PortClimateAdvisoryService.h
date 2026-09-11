#pragma once

#include <QString>
#include <QStringList>

struct PortClimate {
    int tempMinC = 0;
    int tempMaxC = 0;
    int tempMinF = 0;
    int tempMaxF = 0;
    int rainProbabilityPct = 0;
    int windSpeedKmh = 0;
    QString advisoryText;
};

class PortClimateAdvisoryService {
public:
    PortClimate climateForPort(const QString &portName) const;
    QStringList recommendedLayers(const QString &portName) const;
};
