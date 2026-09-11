#pragma once

#include <QString>
#include <QMap>

namespace TripPlanner {

struct Bag {
    QString bagId;
    QString label;
    double limitKg;
    double tareWeightKg;
};

class LuggageBalanceCalculator {
public:
    LuggageBalanceCalculator();

    void addBag(const QString &bagId, const QString &label, double limitKg, double tareWeightKg);
    void addItemWeight(const QString &bagId, double itemWeightKg, int quantity);
    
    double totalWeightKg(const QString &bagId) const;
    bool isOverweight(const QString &bagId) const;
    double remainingAllowanceKg(const QString &bagId) const;

    static double kgToLbs(double kg);
    static double lbsToKg(double lbs);

private:
    QMap<QString, Bag> m_bags;
    QMap<QString, double> m_contentsWeightKg;
};

} // namespace TripPlanner
