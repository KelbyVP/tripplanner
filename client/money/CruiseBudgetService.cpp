#include "CruiseBudgetService.h"

#include "MoneyRates.h"

#include <QSet>
#include <algorithm>
#include <cmath>

namespace {

QString capitalizeWord(const QString &word)
{
    if (word.isEmpty())
        return word;
    return word.left(1).toUpper() + word.mid(1);
}

bool isEuVatTerritory(const QString &countryRaw, const QString &portRaw)
{
    const QString port = portRaw.trimmed().toLower();
    // Special EU customs-exempt ports and non-EU ports around Europe.
    if (port.contains(QLatin1String("gibraltar"))
        || port.contains(QLatin1String("tenerife"))
        || port.contains(QLatin1String("las palmas"))
        || port.contains(QLatin1String("lanzarote"))
        || port.contains(QLatin1String("fuerteventura"))
        || port.contains(QLatin1String("melilla"))
        || port.contains(QLatin1String("ceuta"))
        || port.contains(QLatin1String("tangier"))
        || port.contains(QLatin1String("casablanca"))) {
        return false;
    }

    const QString country = countryRaw.trimmed().toLower();
    static const QSet<QString> euCountries = {
        QStringLiteral("austria"),
        QStringLiteral("belgium"),
        QStringLiteral("bulgaria"),
        QStringLiteral("croatia"),
        QStringLiteral("cyprus"),
        QStringLiteral("czechia"),
        QStringLiteral("denmark"),
        QStringLiteral("estonia"),
        QStringLiteral("finland"),
        QStringLiteral("france"),
        QStringLiteral("germany"),
        QStringLiteral("greece"),
        QStringLiteral("hungary"),
        QStringLiteral("ireland"),
        QStringLiteral("italy"),
        QStringLiteral("latvia"),
        QStringLiteral("lithuania"),
        QStringLiteral("luxembourg"),
        QStringLiteral("malta"),
        QStringLiteral("monaco"),
        QStringLiteral("netherlands"),
        QStringLiteral("poland"),
        QStringLiteral("portugal"),
        QStringLiteral("romania"),
        QStringLiteral("slovenia"),
        QStringLiteral("spain"),
        QStringLiteral("sweden"),
    };
    return euCountries.contains(country);
}

} // namespace

QString CruiseBudgetService::normalizeCategory(const QString &raw)
{
    const QString clean = raw.trimmed().toLower();
    const QStringList known = MoneyRates::expenseCategories();
    if (known.contains(clean))
        return clean;
    return QStringLiteral("other");
}

BudgetEvaluation CruiseBudgetService::evaluateBudget(
    const QVector<ExpenseEntry> &expenses,
    const QMap<QString, double> &categoryBudgetsUsd,
    double obcCreditUsd)
{
    QMap<QString, double> actualByCat;
    double totalActual = 0.0;
    for (const ExpenseEntry &e : expenses) {
        if (e.amount <= 0.0)
            continue;
        const double usd = MoneyRates::convertToUsd(e.amount, e.currency);
        if (usd <= 0.0)
            continue;
        const QString cat = normalizeCategory(e.category);
        actualByCat[cat] += usd;
        totalActual += usd;
    }

    BudgetEvaluation out;
    out.totalActualUsd = totalActual;

    for (const QString &cat : MoneyRates::expenseCategories()) {
        const double limit = std::max(0.0, categoryBudgetsUsd.value(cat, 0.0));
        const double actual = actualByCat.value(cat, 0.0);
        out.totalBudgetUsd += limit;

        CategoryBudgetRow row;
        row.category = cat;
        row.limitUsd = limit;
        row.actualUsd = actual;
        row.remainingUsd = limit - actual;
        if (limit > 0.0) {
            row.progress = std::clamp(actual / limit, 0.0, 1.0);
            row.overLimit = actual > limit + 0.005;
            row.nearLimit = !row.overLimit && (actual / limit) >= 0.90;
            if (!row.overLimit) {
                row.summaryLine = QStringLiteral("%1: %2 / %3 USD (%4 left)")
                                      .arg(capitalizeWord(cat),
                                           MoneyRates::formatFixed(actual),
                                           MoneyRates::formatFixed(limit),
                                           MoneyRates::formatFixed(std::max(0.0, row.remainingUsd)));
            } else {
                row.summaryLine = QStringLiteral("%1: %2 / %3 USD (%4 over)")
                                      .arg(capitalizeWord(cat),
                                           MoneyRates::formatFixed(actual),
                                           MoneyRates::formatFixed(limit),
                                           MoneyRates::formatFixed(-row.remainingUsd));
            }
        } else {
            row.progress = actual > 0.0 ? 1.0 : 0.0;
            row.summaryLine = QStringLiteral("%1: %2 USD spent")
                                  .arg(capitalizeWord(cat), MoneyRates::formatFixed(actual));
        }
        out.categoryRows.append(row);
    }

    out.remainingBudgetUsd = out.totalBudgetUsd - out.totalActualUsd;
    if (out.totalBudgetUsd > 0.0) {
        out.overallProgress = std::clamp(out.totalActualUsd / out.totalBudgetUsd, 0.0, 1.0);
        out.overLimit = out.totalActualUsd > out.totalBudgetUsd + 0.005;
        out.nearLimit = !out.overLimit && (out.totalActualUsd / out.totalBudgetUsd) >= 0.90;
        if (!out.overLimit) {
            out.budgetSummaryLine = QStringLiteral("Spent %1 of %2 USD \u00b7 %3 USD left")
                                        .arg(MoneyRates::formatFixed(out.totalActualUsd),
                                             MoneyRates::formatFixed(out.totalBudgetUsd),
                                             MoneyRates::formatFixed(std::max(0.0, out.remainingBudgetUsd)));
        } else {
            out.budgetSummaryLine = QStringLiteral("Spent %1 of %2 USD \u00b7 %3 USD over")
                                        .arg(MoneyRates::formatFixed(out.totalActualUsd),
                                             MoneyRates::formatFixed(out.totalBudgetUsd),
                                             MoneyRates::formatFixed(-out.remainingBudgetUsd));
        }
    } else {
        out.overallProgress = 0.0;
        out.budgetSummaryLine = QStringLiteral("Spent %1 USD \u00b7 No budget set")
                                    .arg(MoneyRates::formatFixed(out.totalActualUsd));
    }

    out.obcCreditUsd = std::max(0.0, obcCreditUsd);
    out.onboardSpentUsd = actualByCat.value(QStringLiteral("onboard"), 0.0);
    out.obcRemainingUsd = out.obcCreditUsd - out.onboardSpentUsd;
    if (out.obcCreditUsd <= 0.0 && out.onboardSpentUsd <= 0.0) {
        out.obcSummaryLine = QStringLiteral("OBC: 0.00 USD credit");
    } else if (out.obcRemainingUsd >= -0.005) {
        out.obcSummaryLine = QStringLiteral("OBC: %1 USD left of %2 USD (%3 USD used)")
                                 .arg(MoneyRates::formatFixed(std::max(0.0, out.obcRemainingUsd)),
                                      MoneyRates::formatFixed(out.obcCreditUsd),
                                      MoneyRates::formatFixed(out.onboardSpentUsd));
    } else {
        out.obcSummaryLine = QStringLiteral("OBC: 0.00 USD left \u00b7 %1 USD net charge")
                                 .arg(MoneyRates::formatFixed(-out.obcRemainingUsd));
    }

    return out;
}

DrinkPackageResult CruiseBudgetService::evaluateDrinkPackage(const DrinkPackageInput &input)
{
    const int days = std::max(1, input.voyageDays);
    const int party = std::max(1, input.partyCount);
    const double dailyPkg = std::max(0.0, input.dailyPackageCostPerPersonUsd);

    const double dailyMenuPerPerson = std::max(0.0, input.cocktailsPerDay) * 15.0
        + std::max(0.0, input.winePerDay) * 12.0
        + std::max(0.0, input.beerPerDay) * 8.0
        + std::max(0.0, input.coffeeSodaPerDay) * 4.0;
    // NCL charges 20% gratuity on a-la-carte bar drinks.
    const double dailyAlaCartePerPerson = dailyMenuPerPerson * 1.20;

    DrinkPackageResult res;
    res.packageTotalUsd = dailyPkg * party * days;
    res.alaCarteTotalUsd = dailyAlaCartePerPerson * party * days;
    res.differenceUsd = res.alaCarteTotalUsd - res.packageTotalUsd;

    const int roundedDiff = qRound(res.differenceUsd);
    if (roundedDiff > 0)
        res.verdictLine = QStringLiteral("Package saves %1 USD").arg(roundedDiff);
    else if (roundedDiff < 0)
        res.verdictLine = QStringLiteral("Pay per drink saves %1 USD").arg(-roundedDiff);
    else
        res.verdictLine = QStringLiteral("Break-even at %1 USD").arg(qRound(res.packageTotalUsd));

    res.detailLine = QStringLiteral("Package %1 USD vs drinks %2 USD (%3d \u00d7 %4p)")
                         .arg(MoneyRates::formatFixed(res.packageTotalUsd),
                              MoneyRates::formatFixed(res.alaCarteTotalUsd),
                              QString::number(days),
                              QString::number(party));
    return res;
}

DiningWifiResult CruiseBudgetService::evaluateDiningAndWifi(const DiningWifiInput &input)
{
    const int days = std::max(1, input.voyageDays);
    const int party = std::max(1, input.partyCount);
    const int meals = std::max(0, input.specialtyMeals);

    DiningWifiResult res;
    res.diningPackageTotalUsd = std::max(0.0, input.diningPackagePerPersonUsd) * party;
    res.diningAlaCarteTotalUsd = meals * std::max(0.0, input.alaCarteMealUsd) * party;
    const int diningDiff = qRound(res.diningAlaCarteTotalUsd - res.diningPackageTotalUsd);
    if (diningDiff > 0)
        res.diningVerdictLine = QStringLiteral("Dining package saves %1 USD").arg(diningDiff);
    else if (diningDiff < 0)
        res.diningVerdictLine = QStringLiteral("Pay per meal saves %1 USD").arg(-diningDiff);
    else
        res.diningVerdictLine = QStringLiteral("Dining break-even at %1 USD").arg(qRound(res.diningPackageTotalUsd));

    const int totalMinutes = std::max(0, input.dailyWifiMinutes) * days;
    const int extraMinutes = std::max(0, totalMinutes - std::max(0, input.includedFreeAtSeaMinutes));
    res.wifiUpgradeTotalUsd = std::max(0.0, input.wifiUpgradePerDayUsd) * days * party;
    res.wifiPayGoTotalUsd = extraMinutes * std::max(0.0, input.payPerMinuteUsd) * party;
    const int wifiDiff = qRound(res.wifiPayGoTotalUsd - res.wifiUpgradeTotalUsd);
    if (wifiDiff > 0)
        res.wifiVerdictLine = QStringLiteral("Wi-Fi upgrade saves %1 USD").arg(wifiDiff);
    else if (wifiDiff < 0)
        res.wifiVerdictLine = QStringLiteral("Included minutes save %1 USD").arg(-wifiDiff);
    else
        res.wifiVerdictLine = QStringLiteral("Wi-Fi break-even at %1 USD").arg(qRound(res.wifiUpgradeTotalUsd));

    res.serviceChargeTotalUsd = std::max(0.0, input.dailyServiceChargePerPersonUsd) * party * days;
    res.serviceChargeLine = QStringLiteral("Service charges: %1 USD (%2 days \u00d7 %3 guests)")
                                .arg(MoneyRates::formatFixed(res.serviceChargeTotalUsd),
                                     QString::number(days),
                                     QString::number(party));
    return res;
}

EuVatAdvisory CruiseBudgetService::evaluateEuVat(const QVector<DayRow> &days)
{
    EuVatAdvisory adv;
    for (const DayRow &day : days) {
        const QString kind = day.kind.trimmed().toLower();
        if (kind == QLatin1String("sea"))
            continue;
        const QString country = day.country.trimmed();
        const QString port = day.portName.trimmed();
        if (country.isEmpty() && port.isEmpty())
            continue;
        const QString label = !port.isEmpty() ? port : country;
        if (isEuVatTerritory(country, port)) {
            if (!adv.euPorts.contains(label))
                adv.euPorts.append(label);
        } else {
            if (!adv.nonEuPorts.contains(label))
                adv.nonEuPorts.append(label);
        }
    }

    if (adv.euPorts.isEmpty()) {
        adv.status = EuVatStatus::NoEuCalls;
        adv.appliesVoyageWide = false;
        adv.advisoryLine = QStringLiteral("Outside EU waters: no 10-21% EU onboard VAT");
        return adv;
    }

    if (adv.nonEuPorts.isEmpty()) {
        adv.status = EuVatStatus::ExclusiveEuWaters;
        adv.appliesVoyageWide = true;
        adv.advisoryLine = QStringLiteral(
            "All-EU itinerary: 10% dining/drink and 21% retail Spanish/EU VAT applies onboard");
        return adv;
    }

    adv.status = EuVatStatus::ExemptViaNonEuStop;
    adv.appliesVoyageWide = false;
    adv.advisoryLine = QStringLiteral(
        "Non-EU call (%1): exempt from voyage-wide 10-21% EU VAT; local VAT only while docked in EU ports")
        .arg(adv.nonEuPorts.first());
    return adv;
}
