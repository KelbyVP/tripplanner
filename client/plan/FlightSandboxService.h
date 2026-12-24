#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

struct FlightSandboxOption {
    QString id;
    QString label;
    QString airline;
    QString route;
    double priceUsd{0.0};
    int stops{0};
    int shortestLayoverMin{0};
    int arrivalDaysBeforeEmbark{0};
    double arrivalHour{12.0};
    double allAboardHour{16.0};
    double hotelCostUsd{0.0};
    bool isDisembarkReturn{false};
    double departureHour{13.0};
    double gangwayOpenHour{7.0};

    QJsonObject toJson() const;
    static FlightSandboxOption fromJson(const QJsonObject &obj);
};

struct FlightOptionEvaluation {
    FlightSandboxOption option;
    double effectiveCostUsd{0.0};
    double bufferHours{0.0};
    bool tightConnection{false};
    int riskRank{0}; // 0 = Low risk, 1 = Moderate risk, 2 = High missed-ship risk
    QString riskLevel;
    QString riskDetailLine;
};

class FlightSandboxService
{
public:
    FlightSandboxService() = default;

    void setStorageDir(const QString &storageDir);
    QString storageDir() const { return m_storageDir; }

    static FlightOptionEvaluation evaluate(const FlightSandboxOption &option);

    QString saveOption(const QString &tripId, const FlightSandboxOption &input);
    bool removeOption(const QString &tripId, const QString &id);
    QVector<FlightSandboxOption> options(const QString &tripId) const;
    QVector<FlightOptionEvaluation> evaluatedOptions(const QString &tripId) const;
    QString bestOptionSummaryLine(const QString &tripId) const;

private:
    QString m_storageDir;
};
