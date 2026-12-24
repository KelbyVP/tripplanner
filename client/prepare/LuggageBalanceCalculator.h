#pragma once

#include <QMap>
#include <QObject>
#include <QQmlEngine>
#include <QString>

namespace TripPlanner {

struct Bag {
    QString bagId;
    QString label;
    double limitKg{0.0};
    double tareWeightKg{0.0};
};

class LuggageBalanceCalculator : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(LuggageCalc)
    QML_SINGLETON

    Q_PROPERTY(double checkedWeight READ checkedWeight NOTIFY weightsChanged)
    Q_PROPERTY(double carryOnWeight READ carryOnWeight NOTIFY weightsChanged)
    Q_PROPERTY(double checkedLimit READ checkedLimit NOTIFY weightsChanged)
    Q_PROPERTY(double carryOnLimit READ carryOnLimit NOTIFY weightsChanged)
    Q_PROPERTY(bool isCheckedOver READ isCheckedOver NOTIFY weightsChanged)
    Q_PROPERTY(bool isCarryOnOver READ isCarryOnOver NOTIFY weightsChanged)
    Q_PROPERTY(double checkedRemaining READ checkedRemaining NOTIFY weightsChanged)
    Q_PROPERTY(double carryOnRemaining READ carryOnRemaining NOTIFY weightsChanged)

public:
    explicit LuggageBalanceCalculator(QObject *parent);

    static LuggageBalanceCalculator *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    Q_INVOKABLE void addBag(const QString &bagId, const QString &label, double limitKg, double tareWeightKg);
    Q_INVOKABLE void addItemWeight(const QString &bagId, double itemWeightKg, int quantity);
    Q_INVOKABLE void setContentsWeightKg(const QString &bagId, double contentsKg);
    Q_INVOKABLE void setBagLimitKg(const QString &bagId, double limitKg);
    Q_INVOKABLE void setCheckedLimitKg(double limitKg);
    Q_INVOKABLE void setCarryOnLimitKg(double limitKg);
    Q_INVOKABLE void resetBagsToDefaults();

    Q_INVOKABLE QString bagLabel(const QString &bagId) const;
    Q_INVOKABLE double totalWeightKg(const QString &bagId) const;
    Q_INVOKABLE bool isOverweight(const QString &bagId) const;
    Q_INVOKABLE double remainingAllowanceKg(const QString &bagId) const;

    Q_INVOKABLE static double kgToLbs(double kg);
    Q_INVOKABLE static double lbsToKg(double lbs);

    static double estimateItemWeightKg(const QString &category, double explicitWeightKg = 0.0);
    static bool isCarryOnCategory(const QString &category);

    void recordPackEstimateKg(double checkedContentsKg, double carryOnContentsKg);
    double recordedPackCheckedKg() const { return m_recordedPackCheckedKg; }
    double recordedPackCarryOnKg() const { return m_recordedPackCarryOnKg; }
    bool hasRecordedPackEstimate() const { return m_hasRecordedPackEstimate; }

    double checkedWeight() const { return totalWeightKg(QStringLiteral("checked")); }
    double carryOnWeight() const { return totalWeightKg(QStringLiteral("carryon")); }
    double checkedLimit() const { return m_bags.value(QStringLiteral("checked")).limitKg; }
    double carryOnLimit() const { return m_bags.value(QStringLiteral("carryon")).limitKg; }
    bool isCheckedOver() const { return isOverweight(QStringLiteral("checked")); }
    bool isCarryOnOver() const { return isOverweight(QStringLiteral("carryon")); }
    double checkedRemaining() const { return remainingAllowanceKg(QStringLiteral("checked")); }
    double carryOnRemaining() const { return remainingAllowanceKg(QStringLiteral("carryon")); }

signals:
    void weightsChanged();

private:
    QMap<QString, Bag> m_bags;
    QMap<QString, double> m_contentsWeightKg;
    double m_recordedPackCheckedKg{0.0};
    double m_recordedPackCarryOnKg{0.0};
    bool m_hasRecordedPackEstimate{false};
};

} // namespace TripPlanner
