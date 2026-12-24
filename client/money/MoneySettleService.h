#pragma once

#include "ExpenseStore.h"

#include <QString>
#include <QStringList>
#include <QVector>

struct TravelerBalance {
    QString traveler;
    double paidUsd{0.0};
    double shareUsd{0.0};
    double netUsd{0.0};
};

struct SettlementTransfer {
    QString fromTraveler;
    QString toTraveler;
    double amountUsd{0.0};
    QString summaryLine;
};

struct SettleUpSummary {
    double totalUsd{0.0};
    QVector<TravelerBalance> balances;
    QVector<SettlementTransfer> transfers;
    QStringList lines;
};

class MoneySettleService
{
public:
    static SettleUpSummary compute(const QVector<ExpenseEntry> &expenses,
                                   const QStringList &partyRoster = QStringList());
};
