#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>

struct PortClimate {
    Q_GADGET
    Q_PROPERTY(int tempMinC MEMBER tempMinC CONSTANT)
    Q_PROPERTY(int tempMaxC MEMBER tempMaxC CONSTANT)
    Q_PROPERTY(int tempMinF MEMBER tempMinF CONSTANT)
    Q_PROPERTY(int tempMaxF MEMBER tempMaxF CONSTANT)
    Q_PROPERTY(int rainProbabilityPct MEMBER rainProbabilityPct CONSTANT)
    Q_PROPERTY(int windSpeedKmh MEMBER windSpeedKmh CONSTANT)
    Q_PROPERTY(QString advisoryText MEMBER advisoryText CONSTANT)

public:
    int tempMinC = 0;
    int tempMaxC = 0;
    int tempMinF = 0;
    int tempMaxF = 0;
    int rainProbabilityPct = 0;
    int windSpeedKmh = 0;
    QString advisoryText;
};

class PortClimateAdvisoryService : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(ClimateAdvisory)
    QML_SINGLETON

public:
    explicit PortClimateAdvisoryService(QObject *parent = nullptr);

    static PortClimateAdvisoryService *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    Q_INVOKABLE PortClimate climateForPort(const QString &portName) const;
    Q_INVOKABLE QStringList recommendedLayers(const QString &portName) const;
};
