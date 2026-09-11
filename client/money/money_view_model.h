#pragma once

#include "ITripRepository.h"

#include <QObject>
#include <QVariantList>

class MoneyViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int totalGbp READ totalGbp NOTIFY totalsChanged)
    Q_PROPERTY(int totalEur READ totalEur NOTIFY totalsChanged)
    Q_PROPERTY(bool hasForeignCashNeeds READ hasForeignCashNeeds NOTIFY totalsChanged)
    Q_PROPERTY(QVariantList currencyPlans READ currencyPlans NOTIFY plansChanged)

public:
    explicit MoneyViewModel(ITripRepository *repo, QObject *parent = nullptr);

    int totalGbp() const;
    int totalEur() const;
    bool hasForeignCashNeeds() const;
    QVariantList currencyPlans() const;

signals:
    void totalsChanged();
    void plansChanged();

private slots:
    void onDaysChanged();

private:
    ITripRepository *m_repo;
    QVariantList m_plans;
    int m_totalGbp = 0;
    int m_totalEur = 0;
    bool m_hasForeignCashNeeds = false;

    void recompute();
};
