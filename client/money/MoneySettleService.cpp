#include "MoneySettleService.h"

#include "ExpenseCodec.h"
#include "MoneyRates.h"

#include <QMap>
#include <algorithm>
#include <cmath>

namespace {

int coupleGroupFor(const QString &traveler)
{
    if (traveler.compare(QLatin1String("Kelby"), Qt::CaseInsensitive) == 0
        || traveler.compare(QLatin1String("Jill"), Qt::CaseInsensitive) == 0) {
        return 1;
    }
    if (traveler.compare(QLatin1String("Clint"), Qt::CaseInsensitive) == 0
        || traveler.compare(QLatin1String("Dawnell"), Qt::CaseInsensitive) == 0) {
        return 2;
    }
    return 0;
}

QString canonicalName(const QString &raw, const QStringList &roster)
{
    const QString trimmed = raw.trimmed();
    for (const QString &member : roster) {
        if (member.compare(trimmed, Qt::CaseInsensitive) == 0)
            return member;
    }
    return trimmed;
}

QStringList resolveCoupleRepresentatives(const QString &payer, const QStringList &roster)
{
    const int payerGroup = coupleGroupFor(payer);
    QString groupOneRep;
    QString groupTwoRep;
    QStringList extras;

    for (const QString &member : roster) {
        const int g = coupleGroupFor(member);
        if (g == 1 && groupOneRep.isEmpty())
            groupOneRep = member;
        else if (g == 2 && groupTwoRep.isEmpty())
            groupTwoRep = member;
        else if (g == 0 && !extras.contains(member))
            extras.append(member);
    }

    if (payerGroup == 1)
        groupOneRep = payer;
    else if (payerGroup == 2)
        groupTwoRep = payer;
    else if (!extras.contains(payer))
        extras.append(payer);

    QStringList reps;
    if (!groupOneRep.isEmpty())
        reps.append(groupOneRep);
    if (!groupTwoRep.isEmpty())
        reps.append(groupTwoRep);
    reps.append(extras);
    return reps;
}

} // namespace

SettleUpSummary MoneySettleService::compute(const QVector<ExpenseEntry> &expenses,
                                            const QStringList &partyRoster)
{
    QStringList roster = ExpenseCodec::cleanParticipantList(partyRoster);
    if (roster.isEmpty())
        roster = MoneyRates::defaultTravelers();

    QMap<QString, double> paidByPerson;
    QMap<QString, double> shareByPerson;
    QStringList orderedPeople = roster;
    auto ensurePerson = [&](const QString &name) {
        if (!name.isEmpty() && !orderedPeople.contains(name))
            orderedPeople.append(name);
    };

    SettleUpSummary out;
    for (const ExpenseEntry &entry : expenses) {
        if (entry.amount <= 0.0)
            continue;
        const double usd = MoneyRates::convertToUsd(entry.amount, entry.currency);
        if (usd <= 0.0)
            continue;
        out.totalUsd += usd;

        const QString payer = canonicalName(entry.paidBy, roster);
        if (payer.isEmpty())
            continue;
        ensurePerson(payer);
        paidByPerson[payer] += usd;

        QStringList explicitMembers;
        for (const QString &rawMember : entry.participants) {
            const QString member = canonicalName(rawMember, roster);
            if (!member.isEmpty() && !explicitMembers.contains(member)) {
                ensurePerson(member);
                explicitMembers.append(member);
            }
        }

        const QString rule = entry.splitRule.trimmed().toLower();
        QStringList splitTargets;
        if (!explicitMembers.isEmpty()) {
            splitTargets = explicitMembers;
        } else if (rule == QLatin1String("solo")) {
            splitTargets = {payer};
        } else if (rule == QLatin1String("couple")) {
            splitTargets = resolveCoupleRepresentatives(payer, orderedPeople);
        } else {
            splitTargets = orderedPeople;
        }

        if (splitTargets.isEmpty())
            splitTargets = {payer};

        const double perTarget = usd / static_cast<double>(splitTargets.size());
        for (const QString &target : splitTargets) {
            ensurePerson(target);
            shareByPerson[target] += perTarget;
        }
    }

    struct Node {
        QString name;
        double amount;
    };
    QVector<Node> creditors;
    QVector<Node> debtors;

    for (const QString &person : orderedPeople) {
        TravelerBalance bal;
        bal.traveler = person;
        bal.paidUsd = paidByPerson.value(person, 0.0);
        bal.shareUsd = shareByPerson.value(person, 0.0);
        bal.netUsd = bal.paidUsd - bal.shareUsd;
        out.balances.append(bal);

        if (bal.netUsd >= 0.005)
            creditors.append({person, bal.netUsd});
        else if (bal.netUsd <= -0.005)
            debtors.append({person, -bal.netUsd});
    }

    auto byAmountDesc = [](const Node &a, const Node &b) {
        if (std::abs(a.amount - b.amount) > 0.005)
            return a.amount > b.amount;
        return a.name < b.name;
    };
    std::sort(creditors.begin(), creditors.end(), byAmountDesc);
    std::sort(debtors.begin(), debtors.end(), byAmountDesc);

    int di = 0;
    int ci = 0;
    while (di < debtors.size() && ci < creditors.size()) {
        const double rawTransfer = std::min(debtors[di].amount, creditors[ci].amount);
        const double rounded = std::round(rawTransfer * 100.0) / 100.0;
        if (rounded >= 0.01) {
            SettlementTransfer tr;
            tr.fromTraveler = debtors[di].name;
            tr.toTraveler = creditors[ci].name;
            tr.amountUsd = rounded;
            tr.summaryLine = QStringLiteral("%1 owes %2 %3 USD")
                                 .arg(tr.fromTraveler, tr.toTraveler, MoneyRates::formatFixed(rounded));
            out.transfers.append(tr);
            out.lines.append(tr.summaryLine);
        }
        debtors[di].amount -= rawTransfer;
        creditors[ci].amount -= rawTransfer;
        if (debtors[di].amount < 0.005)
            ++di;
        if (creditors[ci].amount < 0.005)
            ++ci;
    }

    return out;
}
