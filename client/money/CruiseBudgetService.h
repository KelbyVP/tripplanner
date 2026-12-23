#pragma once

#include "ExpenseStore.h"
#include "ITripRepository.h"

#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

struct CategoryBudgetRow {
    QString category;
    double limitUsd{0.0};
    double actualUsd{0.0};
    double remainingUsd{0.0};
    double progress{0.0};
    bool nearLimit{false};
    bool overLimit{false};
    QString summaryLine;
};

struct BudgetEvaluation {
    double totalBudgetUsd{0.0};
    double totalActualUsd{0.0};
    double remainingBudgetUsd{0.0};
    double overallProgress{0.0};
    bool nearLimit{false};
    bool overLimit{false};
    QString budgetSummaryLine;
    double obcCreditUsd{0.0};
    double onboardSpentUsd{0.0};
    double obcRemainingUsd{0.0};
    QString obcSummaryLine;
    QVector<CategoryBudgetRow> categoryRows;
};

struct DrinkPackageInput {
    int voyageDays{7};
    int partyCount{2};
    double dailyPackageCostPerPersonUsd{28.50};
    double cocktailsPerDay{2.0};
    double winePerDay{1.0};
    double beerPerDay{1.0};
    double coffeeSodaPerDay{1.0};
};

struct DrinkPackageResult {
    double packageTotalUsd{0.0};
    double alaCarteTotalUsd{0.0};
    double differenceUsd{0.0};
    QString verdictLine;
    QString detailLine;
};

struct DiningWifiInput {
    int voyageDays{7};
    int partyCount{2};
    int specialtyMeals{2};
    double diningPackagePerPersonUsd{40.0};
    double alaCarteMealUsd{60.0};
    double wifiUpgradePerDayUsd{29.99};
    int dailyWifiMinutes{45};
    int includedFreeAtSeaMinutes{150};
    double payPerMinuteUsd{0.75};
    double dailyServiceChargePerPersonUsd{20.0};
};

struct DiningWifiResult {
    double diningPackageTotalUsd{0.0};
    double diningAlaCarteTotalUsd{0.0};
    QString diningVerdictLine;
    double wifiUpgradeTotalUsd{0.0};
    double wifiPayGoTotalUsd{0.0};
    QString wifiVerdictLine;
    double serviceChargeTotalUsd{0.0};
    QString serviceChargeLine;
};

enum class EuVatStatus {
    NoEuCalls,
    ExemptViaNonEuStop,
    ExclusiveEuWaters
};

struct EuVatAdvisory {
    EuVatStatus status{EuVatStatus::NoEuCalls};
    bool appliesVoyageWide{false};
    QStringList euPorts;
    QStringList nonEuPorts;
    QString advisoryLine;
};

class CruiseBudgetService
{
public:
    static QString normalizeCategory(const QString &raw);

    static BudgetEvaluation evaluateBudget(const QVector<ExpenseEntry> &expenses,
                                           const QMap<QString, double> &categoryBudgetsUsd,
                                           double obcCreditUsd);

    static DrinkPackageResult evaluateDrinkPackage(const DrinkPackageInput &input);
    static DiningWifiResult evaluateDiningAndWifi(const DiningWifiInput &input);
    static EuVatAdvisory evaluateEuVat(const QVector<DayRow> &days);
};
