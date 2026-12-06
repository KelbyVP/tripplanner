#include "PortClimateAdvisoryService.h"
#include "QmlSingleton.h"

#include "PackReader.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

#include <cmath>

// Qt's Q_INIT_RESOURCE declares inside the calling namespace; these callers sit in an anonymous one.
int qInitResources_portclimate();

namespace {

const QJsonObject &portClimatePack()
{
    static const QJsonObject pack = [] {
        ::qInitResources_portclimate();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/port_climate/packs/2026.09.1.json"));
        if (!read.ok())
            return QJsonObject();
        return read.document.object();
    }();
    return pack;
}

QJsonObject bandFor(const QString &portName)
{
    const QJsonArray ports = portClimatePack().value(QStringLiteral("ports")).toArray();
    for (const QJsonValue &row : ports) {
        const QJsonObject port = row.toObject();
        if (port.value(QStringLiteral("port_name")).toString() == portName)
            return port;
        const QJsonArray aliases = port.value(QStringLiteral("aliases")).toArray();
        for (const QJsonValue &alias : aliases) {
            if (alias.toString() == portName)
                return port;
        }
    }
    return portClimatePack().value(QStringLiteral("default")).toObject();
}

void appendLayers(QStringList &layers, const QJsonArray &names)
{
    for (const QJsonValue &name : names)
        layers.append(name.toString());
}

} // namespace

PortClimateAdvisoryService::PortClimateAdvisoryService(QObject *parent)
    : QObject(parent)
{
}

PortClimateAdvisoryService *PortClimateAdvisoryService::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<PortClimateAdvisoryService>(engine, [engine] {
        return new PortClimateAdvisoryService(engine);
    });
}

static void setTemps(PortClimate &climate, int minC, int maxC) {
    climate.tempMinC = minC;
    climate.tempMaxC = maxC;
    climate.tempMinF = std::round((minC * 9.0 / 5.0) + 32);
    climate.tempMaxF = std::round((maxC * 9.0 / 5.0) + 32);
}

PortClimate PortClimateAdvisoryService::climateForPort(const QString &portName) const {
    const QJsonObject band = bandFor(portName);
    PortClimate c;
    setTemps(c,
             band.value(QStringLiteral("temp_min_c")).toInt(),
             band.value(QStringLiteral("temp_max_c")).toInt());
    c.rainProbabilityPct = band.value(QStringLiteral("rain_probability_pct")).toInt();
    c.windSpeedKmh = band.value(QStringLiteral("wind_speed_kmh")).toInt();
    c.advisoryText = band.value(QStringLiteral("advisory_text")).toString();
    return c;
}

QStringList PortClimateAdvisoryService::recommendedLayers(const QString &portName) const {
    const PortClimate c = climateForPort(portName);
    const QJsonObject rules = portClimatePack().value(QStringLiteral("layering_rules")).toObject();
    QStringList layers;
    if (c.tempMaxC <= rules.value(QStringLiteral("warm_high_at_most_c")).toInt())
        appendLayers(layers, rules.value(QStringLiteral("warm_layers")).toArray());
    else
        appendLayers(layers, rules.value(QStringLiteral("mild_layers")).toArray());
    if (c.rainProbabilityPct > rules.value(QStringLiteral("rain_above_pct")).toInt())
        layers.append(rules.value(QStringLiteral("rain_layer")).toString());
    if (c.windSpeedKmh > rules.value(QStringLiteral("wind_above_kmh")).toInt())
        layers.append(rules.value(QStringLiteral("wind_layer")).toString());
    return layers;
}
