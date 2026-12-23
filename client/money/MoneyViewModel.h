#pragma once

#include "CruiseBudgetService.h"
#include "ExpenseStore.h"
#include "ITripRepository.h"

#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QVariantList>

class MoneyViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Money)
    QML_SINGLETON

    Q_PROPERTY(int totalGbp READ totalGbp NOTIFY totalsChanged)
    Q_PROPERTY(int totalEur READ totalEur NOTIFY totalsChanged)
    Q_PROPERTY(bool hasForeignCashNeeds READ hasForeignCashNeeds NOTIFY totalsChanged)
    Q_PROPERTY(QVariantList currencyPlans READ currencyPlans NOTIFY plansChanged)
    Q_PROPERTY(QString emptyLine READ emptyLine CONSTANT)
    Q_PROPERTY(QStringList supportedCurrencies READ supportedCurrencies CONSTANT)
    Q_PROPERTY(QString tipLine READ tipLine NOTIFY tipChanged)
    Q_PROPERTY(QString totalLine READ totalLine NOTIFY tipChanged)
    Q_PROPERTY(QString tipEtiquetteLine READ tipEtiquetteLine NOTIFY tipChanged)
    Q_PROPERTY(QString billLabel READ billLabel NOTIFY tipChanged)
    Q_PROPERTY(QString tipWhyLine READ tipWhyLine CONSTANT)
    Q_PROPERTY(double tipBill READ tipBill WRITE setTipBill NOTIFY tipChanged)
    Q_PROPERTY(QString tipCurrency READ tipCurrency WRITE setTipCurrency NOTIFY tipChanged)
    Q_PROPERTY(QString tipCategory READ tipCategory WRITE setTipCategory NOTIFY tipChanged)
    Q_PROPERTY(QString convertedLine READ convertedLine NOTIFY exchangeChanged)
    Q_PROPERTY(QString rateSummaryLine READ rateSummaryLine NOTIFY exchangeChanged)
    Q_PROPERTY(QString exchangeWhyLine READ exchangeWhyLine CONSTANT)
    Q_PROPERTY(double exchangeAmount READ exchangeAmount WRITE setExchangeAmount NOTIFY exchangeChanged)
    Q_PROPERTY(QString baseCurrency READ baseCurrency WRITE setBaseCurrency NOTIFY exchangeChanged)
    Q_PROPERTY(QString targetCurrency READ targetCurrency WRITE setTargetCurrency NOTIFY exchangeChanged)

    Q_PROPERTY(QStringList expenseCategories READ expenseCategories CONSTANT)
    Q_PROPERTY(QStringList travelerNames READ travelerNames CONSTANT)
    Q_PROPERTY(QStringList splitRuleChoices READ splitRuleChoices CONSTANT)
    Q_PROPERTY(QVariantList expenses READ expenses NOTIFY expensesChanged)
    Q_PROPERTY(int expenseCount READ expenseCount NOTIFY expensesChanged)
    Q_PROPERTY(QString expenseTotalLine READ expenseTotalLine NOTIFY expensesChanged)
    Q_PROPERTY(QStringList settleUpLines READ settleUpLines NOTIFY expensesChanged)
    Q_PROPERTY(bool hasSettleUp READ hasSettleUp NOTIFY expensesChanged)
    Q_PROPERTY(QVariantList travelerBalances READ travelerBalances NOTIFY expensesChanged)

    Q_PROPERTY(QString expensesHeaderLabel READ expensesHeaderLabel CONSTANT)
    Q_PROPERTY(QString settleUpTitle READ settleUpTitle CONSTANT)
    Q_PROPERTY(QString addExpenseActionLabel READ addExpenseActionLabel CONSTANT)
    Q_PROPERTY(QString cashToggleLabel READ cashToggleLabel CONSTANT)
    Q_PROPERTY(QString activityCashLabel READ activityCashLabel CONSTANT)
    Q_PROPERTY(QString cashSpentLabel READ cashSpentLabel CONSTANT)
    Q_PROPERTY(QString applyLabel READ applyLabel CONSTANT)
    Q_PROPERTY(QString recordLabel READ recordLabel CONSTANT)
    Q_PROPERTY(QString budgetCardTitle READ budgetCardTitle CONSTANT)
    Q_PROPERTY(QString nclSectionTitle READ nclSectionTitle CONSTANT)
    Q_PROPERTY(QString euVatSectionTitle READ euVatSectionTitle CONSTANT)

    Q_PROPERTY(QVariantList categoryBudgetRows READ categoryBudgetRows NOTIFY budgetChanged)
    Q_PROPERTY(double totalBudgetUsd READ totalBudgetUsd NOTIFY budgetChanged)
    Q_PROPERTY(double totalActualUsd READ totalActualUsd NOTIFY budgetChanged)
    Q_PROPERTY(double budgetProgress READ budgetProgress NOTIFY budgetChanged)
    Q_PROPERTY(bool budgetNearLimit READ budgetNearLimit NOTIFY budgetChanged)
    Q_PROPERTY(bool budgetOverLimit READ budgetOverLimit NOTIFY budgetChanged)
    Q_PROPERTY(QString budgetSummaryLine READ budgetSummaryLine NOTIFY budgetChanged)
    Q_PROPERTY(double obcCreditUsd READ obcCreditUsd WRITE setObcCreditUsd NOTIFY budgetChanged)
    Q_PROPERTY(double obcRemainingUsd READ obcRemainingUsd NOTIFY budgetChanged)
    Q_PROPERTY(QString obcSummaryLine READ obcSummaryLine NOTIFY budgetChanged)

    Q_PROPERTY(int voyageDays READ voyageDays WRITE setVoyageDays NOTIFY budgetChanged)
    Q_PROPERTY(int partyCount READ partyCount WRITE setPartyCount NOTIFY budgetChanged)
    Q_PROPERTY(double dailyDrinkPackageUsd READ dailyDrinkPackageUsd WRITE setDailyDrinkPackageUsd NOTIFY budgetChanged)
    Q_PROPERTY(double cocktailsPerDay READ cocktailsPerDay WRITE setCocktailsPerDay NOTIFY budgetChanged)
    Q_PROPERTY(double winePerDay READ winePerDay WRITE setWinePerDay NOTIFY budgetChanged)
    Q_PROPERTY(double beerPerDay READ beerPerDay WRITE setBeerPerDay NOTIFY budgetChanged)
    Q_PROPERTY(double coffeeSodaPerDay READ coffeeSodaPerDay WRITE setCoffeeSodaPerDay NOTIFY budgetChanged)
    Q_PROPERTY(QString drinkPackageVerdictLine READ drinkPackageVerdictLine NOTIFY budgetChanged)
    Q_PROPERTY(QString drinkPackageDetailLine READ drinkPackageDetailLine NOTIFY budgetChanged)
    Q_PROPERTY(QString voyagePartyLine READ voyagePartyLine NOTIFY budgetChanged)
    Q_PROPERTY(QString drinkMixLine READ drinkMixLine NOTIFY budgetChanged)

    Q_PROPERTY(int specialtyMeals READ specialtyMeals WRITE setSpecialtyMeals NOTIFY budgetChanged)
    Q_PROPERTY(double diningPackageUsd READ diningPackageUsd WRITE setDiningPackageUsd NOTIFY budgetChanged)
    Q_PROPERTY(double alaCarteMealUsd READ alaCarteMealUsd WRITE setAlaCarteMealUsd NOTIFY budgetChanged)
    Q_PROPERTY(QString diningVerdictLine READ diningVerdictLine NOTIFY budgetChanged)
    Q_PROPERTY(double wifiUpgradeDailyUsd READ wifiUpgradeDailyUsd WRITE setWifiUpgradeDailyUsd NOTIFY budgetChanged)
    Q_PROPERTY(int dailyWifiMinutes READ dailyWifiMinutes WRITE setDailyWifiMinutes NOTIFY budgetChanged)
    Q_PROPERTY(int includedWifiMinutes READ includedWifiMinutes WRITE setIncludedWifiMinutes NOTIFY budgetChanged)
    Q_PROPERTY(QString wifiVerdictLine READ wifiVerdictLine NOTIFY budgetChanged)
    Q_PROPERTY(double dailyServiceChargeUsd READ dailyServiceChargeUsd WRITE setDailyServiceChargeUsd NOTIFY budgetChanged)
    Q_PROPERTY(QString serviceChargeLine READ serviceChargeLine NOTIFY budgetChanged)
    Q_PROPERTY(QString diningWifiMixLine READ diningWifiMixLine NOTIFY budgetChanged)

    Q_PROPERTY(bool euVatAppliesVoyageWide READ euVatAppliesVoyageWide NOTIFY budgetChanged)
    Q_PROPERTY(QString euVatAdvisoryLine READ euVatAdvisoryLine NOTIFY budgetChanged)

public:
    explicit MoneyViewModel(QObject *parent);
    explicit MoneyViewModel(ITripRepository *repo, QObject *parent = nullptr);

    static MoneyViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    /// What one pack line asks for, by its unit: `flat`, `per_person`,
    /// `per_port_day` or `per_person_per_port_day`.
    static double lineAmount(const QJsonObject &line, int partySize, int portDays);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_repo; }

    void setExpenseStore(ExpenseStore *store);
    ExpenseStore *expenseStore() const { return m_expenseStore; }

    void setStateStoragePath(const QString &path);
    QString stateStoragePath() const { return m_stateStoragePath; }

    void setActiveTripId(const QString &tripId);
    QString activeTripId() const { return m_activeTripId; }

    int totalGbp() const;
    int totalEur() const;
    bool hasForeignCashNeeds() const;
    QVariantList currencyPlans() const;
    QString emptyLine() const;
    QStringList supportedCurrencies() const;

    QString tipLine() const;
    QString totalLine() const;
    QString tipEtiquetteLine() const;
    QString billLabel() const;
    QString tipWhyLine() const;
    double tipBill() const { return m_tipBill; }
    QString tipCurrency() const { return m_tipCurrency; }
    QString tipCategory() const { return m_tipCategory; }
    Q_INVOKABLE void setTipBill(double bill);
    Q_INVOKABLE void setTipCurrency(const QString &currency);
    Q_INVOKABLE void setTipCategory(const QString &category);

    QString convertedLine() const;
    QString rateSummaryLine() const;
    QString exchangeWhyLine() const;
    double exchangeAmount() const { return m_exchangeAmount; }
    QString baseCurrency() const { return m_baseCurrency; }
    QString targetCurrency() const { return m_targetCurrency; }
    Q_INVOKABLE void setExchangeAmount(double amount);
    Q_INVOKABLE void setBaseCurrency(const QString &currency);
    Q_INVOKABLE void setTargetCurrency(const QString &currency);

    QStringList expenseCategories() const;
    QStringList travelerNames() const;
    QStringList splitRuleChoices() const;
    QVariantList expenses() const;
    int expenseCount() const;
    QString expenseTotalLine() const;
    QStringList settleUpLines() const;
    bool hasSettleUp() const;
    QVariantList travelerBalances() const;

    QString expensesHeaderLabel() const;
    QString settleUpTitle() const;
    QString addExpenseActionLabel() const;
    QString cashToggleLabel() const;
    QString activityCashLabel() const;
    QString cashSpentLabel() const;
    QString applyLabel() const;
    QString recordLabel() const;
    QString budgetCardTitle() const;
    QString nclSectionTitle() const;
    QString euVatSectionTitle() const;

    Q_INVOKABLE QString addExpense(double amount, const QString &currency,
                                   const QString &note = QString(),
                                   const QString &dateIso = QString());
    Q_INVOKABLE QString addDetailedExpense(double amount, const QString &currency,
                                           const QString &note, const QString &dateIso,
                                           const QString &category, const QString &paidBy,
                                           const QStringList &participants, bool isCash,
                                           const QString &receiptPath,
                                           const QString &splitRule = QString());
    Q_INVOKABLE void removeExpense(const QString &expenseId);

    Q_INVOKABLE void setPlannedActivityCash(const QString &currencyCode, double amount);
    Q_INVOKABLE double plannedActivityCashFor(const QString &currencyCode) const;
    Q_INVOKABLE void recordCashSpent(const QString &currencyCode, double amount);
    Q_INVOKABLE void setCashSpent(const QString &currencyCode, double totalAmount);
    Q_INVOKABLE double cashSpentFor(const QString &currencyCode) const;
    Q_INVOKABLE QString cashRemainingLine(const QString &currencyCode) const;

    Q_INVOKABLE void setCategoryBudgetUsd(const QString &category, double limitUsd);
    Q_INVOKABLE double categoryBudgetUsd(const QString &category) const;
    QVariantList categoryBudgetRows() const;
    double totalBudgetUsd() const;
    double totalActualUsd() const;
    double budgetProgress() const;
    bool budgetNearLimit() const;
    bool budgetOverLimit() const;
    QString budgetSummaryLine() const;

    double obcCreditUsd() const;
    Q_INVOKABLE void setObcCreditUsd(double creditUsd);
    double obcRemainingUsd() const;
    QString obcSummaryLine() const;

    int voyageDays() const;
    Q_INVOKABLE void setVoyageDays(int days);
    int partyCount() const;
    Q_INVOKABLE void setPartyCount(int count);
    double dailyDrinkPackageUsd() const;
    Q_INVOKABLE void setDailyDrinkPackageUsd(double costUsd);
    double cocktailsPerDay() const;
    Q_INVOKABLE void setCocktailsPerDay(double count);
    double winePerDay() const;
    Q_INVOKABLE void setWinePerDay(double count);
    double beerPerDay() const;
    Q_INVOKABLE void setBeerPerDay(double count);
    double coffeeSodaPerDay() const;
    Q_INVOKABLE void setCoffeeSodaPerDay(double count);
    QString drinkPackageVerdictLine() const;
    QString drinkPackageDetailLine() const;
    QString voyagePartyLine() const;
    QString drinkMixLine() const;

    int specialtyMeals() const;
    Q_INVOKABLE void setSpecialtyMeals(int meals);
    double diningPackageUsd() const;
    Q_INVOKABLE void setDiningPackageUsd(double costUsd);
    double alaCarteMealUsd() const;
    Q_INVOKABLE void setAlaCarteMealUsd(double costUsd);
    QString diningVerdictLine() const;
    double wifiUpgradeDailyUsd() const;
    Q_INVOKABLE void setWifiUpgradeDailyUsd(double costUsd);
    int dailyWifiMinutes() const;
    Q_INVOKABLE void setDailyWifiMinutes(int minutes);
    int includedWifiMinutes() const;
    Q_INVOKABLE void setIncludedWifiMinutes(int minutes);
    QString wifiVerdictLine() const;
    double dailyServiceChargeUsd() const;
    Q_INVOKABLE void setDailyServiceChargeUsd(double costUsd);
    QString serviceChargeLine() const;
    QString diningWifiMixLine() const;

    bool euVatAppliesVoyageWide() const;
    QString euVatAdvisoryLine() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void swapExchangeCurrencies();

signals:
    void totalsChanged();
    void plansChanged();
    void tipChanged();
    void exchangeChanged();
    void expensesChanged();
    void budgetChanged();

private slots:
    void onDaysChanged();

private:
    struct TripMoneyState {
        QMap<QString, double> plannedActivityCash;
        QMap<QString, double> cashSpent;
        QMap<QString, double> categoryBudgetsUsd;
        double obcCreditUsd{0.0};
        int voyageDaysOverride{0};
        int partyCount{2};
        double dailyDrinkPackageUsd{28.50};
        double cocktailsPerDay{2.0};
        double winePerDay{1.0};
        double beerPerDay{1.0};
        double coffeeSodaPerDay{1.0};
        int specialtyMeals{2};
        double diningPackageUsd{40.0};
        double alaCarteMealUsd{60.0};
        double wifiUpgradeDailyUsd{29.99};
        int dailyWifiMinutes{45};
        int includedWifiMinutes{150};
        double dailyServiceChargeUsd{20.0};
    };

    ITripRepository *m_repo{nullptr};
    ExpenseStore *m_expenseStore{nullptr};
    QString m_stateStoragePath;
    QString m_activeTripId;
    QMap<QString, TripMoneyState> m_tripStates;
    QMap<QString, int> m_baseCashByCurrency;
    QVariantList m_plans;
    int m_totalGbp = 0;
    int m_totalEur = 0;
    bool m_hasForeignCashNeeds = false;
    double m_tipBill = 35.0;
    QString m_tipCurrency{QStringLiteral("EUR")};
    QString m_tipCategory{QStringLiteral("taxi")};
    double m_exchangeAmount = 100.0;
    QString m_baseCurrency{QStringLiteral("USD")};
    QString m_targetCurrency{QStringLiteral("EUR")};

    QString stateTripKey() const;
    TripMoneyState currentTripState() const;
    TripMoneyState &mutableTripState();
    void loadPersistedState();
    void savePersistedState() const;

    BudgetEvaluation currentBudgetEvaluation() const;
    DrinkPackageInput currentDrinkInput() const;
    DiningWifiInput currentDiningWifiInput() const;
    QVector<ExpenseEntry> activeExpenses() const;

    void connectRateUpdates();
    void recompute();
};
