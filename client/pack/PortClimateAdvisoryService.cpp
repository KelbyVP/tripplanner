#include "PortClimateAdvisoryService.h"
#include <cmath>

PortClimateAdvisoryService::PortClimateAdvisoryService(QObject *parent)
    : QObject(parent)
{
}

PortClimateAdvisoryService *PortClimateAdvisoryService::create(QQmlEngine *engine, QJSEngine *)
{
    static PortClimateAdvisoryService *instance = nullptr;
    if (!instance) {
        instance = new PortClimateAdvisoryService(engine);
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

static void setTemps(PortClimate &climate, int minC, int maxC) {
    climate.tempMinC = minC;
    climate.tempMaxC = maxC;
    climate.tempMinF = std::round((minC * 9.0 / 5.0) + 32);
    climate.tempMaxF = std::round((maxC * 9.0 / 5.0) + 32);
}

PortClimate PortClimateAdvisoryService::climateForPort(const QString &portName) const {
    PortClimate c;
    if (portName == "Halifax") {
        setTemps(c, 5, 12);
        c.rainProbabilityPct = 60;
        c.windSpeedKmh = 20;
        c.advisoryText = "Cool and potentially wet. Dress warmly.";
    } else if (portName == "Sydney NS") {
        setTemps(c, 4, 11);
        c.rainProbabilityPct = 65;
        c.windSpeedKmh = 22;
        c.advisoryText = "Cool and breezy. Prepare for rain.";
    } else if (portName == "Ponta Delgada") {
        setTemps(c, 17, 22);
        c.rainProbabilityPct = 40;
        c.windSpeedKmh = 25;
        c.advisoryText = "Mild and humid. Occasional showers.";
    } else if (portName == "Madeira") {
        setTemps(c, 19, 25);
        c.rainProbabilityPct = 25;
        c.windSpeedKmh = 15;
        c.advisoryText = "Warm and pleasant. Good weather expected.";
    } else if (portName == "Gibraltar") {
        setTemps(c, 17, 23);
        c.rainProbabilityPct = 30;
        c.windSpeedKmh = 20;
        c.advisoryText = "Mild Mediterranean climate. Pleasant.";
    } else if (portName == "Motril") {
        setTemps(c, 15, 24);
        c.rainProbabilityPct = 20;
        c.windSpeedKmh = 12;
        c.advisoryText = "Warm and mostly dry.";
    } else if (portName == "Melilla") {
        setTemps(c, 16, 24);
        c.rainProbabilityPct = 25;
        c.windSpeedKmh = 15;
        c.advisoryText = "Warm with coastal breezes.";
    } else if (portName == "Ibiza") {
        setTemps(c, 16, 24);
        c.rainProbabilityPct = 30;
        c.windSpeedKmh = 15;
        c.advisoryText = "Warm and pleasant. Can be breezy at night.";
    } else if (portName == "Palma") {
        setTemps(c, 15, 24);
        c.rainProbabilityPct = 35;
        c.windSpeedKmh = 14;
        c.advisoryText = "Mild to warm. Occasional autumn showers.";
    } else if (portName == "Barcelona") {
        setTemps(c, 15, 23);
        c.rainProbabilityPct = 40;
        c.windSpeedKmh = 16;
        c.advisoryText = "Mild. Prepare for mixed weather.";
    } else {
        setTemps(c, 15, 20);
        c.rainProbabilityPct = 50;
        c.windSpeedKmh = 15;
        c.advisoryText = "Average conditions expected.";
    }
    return c;
}

QStringList PortClimateAdvisoryService::recommendedLayers(const QString &portName) const {
    PortClimate c = climateForPort(portName);
    QStringList layers;
    
    if (c.tempMaxC < 15) {
        layers << "Warm Fleece" << "Light Jacket" << "Long Pants";
    } else {
        layers << "T-Shirt" << "Light Sweater" << "Shorts or Light Pants";
    }
    
    if (c.rainProbabilityPct > 35) {
        layers << "Rain Shell";
    }
    
    if (c.windSpeedKmh > 15) {
        layers << "Windbreaker";
    }
    
    return layers;
}
