#pragma once

#include "ExpenseStore.h"
#include "ITripRepository.h"

#include <QJsonObject>
#include <QObject>
#include <QQmlEngine>
#include <QString>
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
    Q_PROPERTY(QString tipLine READ tipLine NOTIFY tipChanged)
    Q_PROPERTY(QString totalLine READ totalLine NOTIFY tipChanged)
    Q_PROPERTY(double tipBill READ tipBill WRITE setTipBill NOTIFY tipChanged)
    Q_PROPERTY(QString tipCurrency READ tipCurrency WRITE setTipCurrency NOTIFY tipChanged)
    Q_PROPERTY(QString tipCategory READ tipCategory WRITE setTipCategory NOTIFY tipChanged)
    Q_PROPERTY(QString convertedLine READ convertedLine NOTIFY exchangeChanged)
    Q_PROPERTY(QString rateSummaryLine READ rateSummaryLine NOTIFY exchangeChanged)
    Q_PROPERTY(double exchangeAmount READ exchangeAmount WRITE setExchangeAmount NOTIFY exchangeChanged)
    Q_PROPERTY(QString baseCurrency READ baseCurrency WRITE setBaseCurrency NOTIFY exchangeChanged)
    Q_PROPERTY(QString targetCurrency READ targetCurrency WRITE setTargetCurrency NOTIFY exchangeChanged)
    Q_PROPERTY(QVariantList expenses READ expenses NOTIFY expensesChanged)
    Q_PROPERTY(int expenseCount READ expenseCount NOTIFY expensesChanged)
    Q_PROPERTY(QString expenseTotalLine READ expenseTotalLine NOTIFY expensesChanged)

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

    void setActiveTripId(const QString &tripId);
    QString activeTripId() const { return m_activeTripId; }

    int totalGbp() const;
    int totalEur() const;
    bool hasForeignCashNeeds() const;
    QVariantList currencyPlans() const;
    QString emptyLine() const;
    QString tipLine() const;
    QString totalLine() const;
    double tipBill() const { return m_tipBill; }
    QString tipCurrency() const { return m_tipCurrency; }
    QString tipCategory() const { return m_tipCategory; }
    Q_INVOKABLE void setTipBill(double bill);
    Q_INVOKABLE void setTipCurrency(const QString &currency);
    Q_INVOKABLE void setTipCategory(const QString &category);
    QString convertedLine() const;
    QString rateSummaryLine() const;
    double exchangeAmount() const { return m_exchangeAmount; }
    QString baseCurrency() const { return m_baseCurrency; }
    QString targetCurrency() const { return m_targetCurrency; }
    Q_INVOKABLE void setExchangeAmount(double amount);
    Q_INVOKABLE void setBaseCurrency(const QString &currency);
    Q_INVOKABLE void setTargetCurrency(const QString &currency);

    QVariantList expenses() const;
    int expenseCount() const;
    QString expenseTotalLine() const;
    Q_INVOKABLE QString addExpense(double amount, const QString &currency,
                                   const QString &note = QString(),
                                   const QString &dateIso = QString());
    Q_INVOKABLE void removeExpense(const QString &expenseId);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void swapExchangeCurrencies();

signals:
    void totalsChanged();
    void plansChanged();
    void tipChanged();
    void exchangeChanged();
    void expensesChanged();

private slots:
    void onDaysChanged();

private:
    ITripRepository *m_repo{nullptr};
    ExpenseStore *m_expenseStore{nullptr};
    QString m_activeTripId;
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

    void connectRateUpdates();
    void recompute();
};
