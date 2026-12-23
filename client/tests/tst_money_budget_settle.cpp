#include <QtTest>

#include "CurrencyConverterService.h"
#include "ExpenseCodec.h"
#include "ExpenseStore.h"
#include "RecordId.h"
#include "fake/FakeTripRepository.h"
#include "money/CruiseBudgetService.h"
#include "money/MoneyRates.h"
#include "money/MoneySettleService.h"
#include "money/MoneyViewModel.h"
#include "support/EscapeDays.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <cmath>

namespace {

DayRow makeDay(const QDate &date, const QString &kind, const QString &portName,
               const QString &country)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    return row;
}

} // namespace

class TstMoneyBudgetSettle : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void expenseCodecPreservesDefaultJsonShapeAndRoundTripsDetailedFields();
    void moneyRatesCoversAllEightCurrenciesAndTipCustoms();
    void settleServiceHandlesCoupleEvenSoloAndExplicitParticipantSplits();
    void cruiseBudgetEvaluatesCategoriesObcBreakEvenAndEuVat();
    void viewModelIntegratesDetailedExpensesCashReconciliationAndPersistence();
};

void TstMoneyBudgetSettle::init()
{
    CurrencyConverterService::instance()->clearLiveQuotes();
}

void TstMoneyBudgetSettle::cleanup()
{
    CurrencyConverterService::instance()->clearLiveQuotes();
}

void TstMoneyBudgetSettle::expenseCodecPreservesDefaultJsonShapeAndRoundTripsDetailedFields()
{
    // Critical pin: default ExpenseEntry::toJson() must emit zero extra keys
    // so CatalogRemote's local.toJson() == ex.toJson() comparison stays identical.
    ExpenseEntry legacy;
    legacy.id = QStringLiteral("exp000000000001");
    legacy.tripId = QStringLiteral("trp000000000001");
    legacy.date = QDate(2026, 10, 8);
    legacy.amount = 42.50;
    legacy.currency = QStringLiteral("EUR");
    legacy.note = QStringLiteral("Paella");
    legacy.splitRule = QString();

    const QJsonObject legacyJson = legacy.toJson();
    QCOMPARE(legacyJson.keys().size(), 7);
    QVERIFY(!legacyJson.contains(QStringLiteral("category")));
    QVERIFY(!legacyJson.contains(QStringLiteral("paidBy")));
    QVERIFY(!legacyJson.contains(QStringLiteral("participants")));
    QVERIFY(!legacyJson.contains(QStringLiteral("isCash")));
    QVERIFY(!legacyJson.contains(QStringLiteral("receiptPath")));

    const ExpenseEntry decodedLegacy = ExpenseEntry::fromJson(legacyJson);
    QCOMPARE(decodedLegacy.toJson(), legacyJson);
    QVERIFY(decodedLegacy.category.isEmpty());
    QVERIFY(decodedLegacy.paidBy.isEmpty());
    QVERIFY(decodedLegacy.participants.isEmpty());
    QVERIFY(!decodedLegacy.isCash);
    QVERIFY(decodedLegacy.receiptPath.isEmpty());

    // Detailed entry round-trips all optional fields through ExpenseStore SQLite storage.
    ExpenseEntry rich;
    rich.id = QStringLiteral("exp000000000002");
    rich.tripId = QStringLiteral("trp000000000001");
    rich.date = QDate(2026, 10, 9);
    rich.amount = 120.0;
    rich.currency = QStringLiteral("eur");
    rich.note = QStringLiteral("Alhambra transfer");
    rich.splitRule = QStringLiteral("couple");
    rich.category = QStringLiteral("  Transit ");
    rich.paidBy = QStringLiteral(" Kelby ");
    rich.participants = {QStringLiteral("Kelby"), QStringLiteral(" Clint "), QStringLiteral(""), QStringLiteral("Kelby")};
    rich.isCash = true;
    rich.receiptPath = QStringLiteral(" /storage/receipts/taxi_01.jpg ");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dbPath = dir.filePath(QStringLiteral("expenses.sqlite"));
    {
        ExpenseStore store;
        store.setStoragePath(dbPath);
        store.clear();
        store.saveExpense(rich);
        QCOMPARE(store.forTrip(rich.tripId).size(), 1);
    }

    ExpenseStore reloaded;
    reloaded.setStoragePath(dbPath);
    const QVector<ExpenseEntry> list = reloaded.forTrip(rich.tripId);
    QCOMPARE(list.size(), 1);
    const ExpenseEntry got = list.first();
    QCOMPARE(got.currency, QStringLiteral("EUR"));
    QCOMPARE(got.category, QStringLiteral("transit"));
    QCOMPARE(got.paidBy, QStringLiteral("Kelby"));
    QCOMPARE(got.splitRule, QStringLiteral("couple"));
    QCOMPARE(got.participants, QStringList({QStringLiteral("Kelby"), QStringLiteral("Clint")}));
    QVERIFY(got.isCash);
    QCOMPARE(got.receiptPath, QStringLiteral("/storage/receipts/taxi_01.jpg"));
}

void TstMoneyBudgetSettle::moneyRatesCoversAllEightCurrenciesAndTipCustoms()
{
    const QStringList codes = MoneyRates::supportedCurrencies();
    QCOMPARE(codes, QStringList({
        QStringLiteral("USD"), QStringLiteral("EUR"), QStringLiteral("GBP"), QStringLiteral("CAD"),
        QStringLiteral("CHF"), QStringLiteral("AUD"), QStringLiteral("JPY"), QStringLiteral("MXN")
    }));
    QCOMPARE(MoneyRates::expenseCategories().size(), 6);
    QCOMPARE(MoneyRates::defaultTravelers().size(), 4);
    QCOMPARE(MoneyRates::splitRuleChoices().size(), 3);

    // Offline planning conversions for CHF, AUD, JPY, MXN + cross-currency
    QCOMPARE_LE(std::abs(MoneyRates::convert(100.0, QStringLiteral("USD"), QStringLiteral("CHF")) - 88.0), 0.01);
    QCOMPARE_LE(std::abs(MoneyRates::convert(88.0, QStringLiteral("CHF"), QStringLiteral("USD")) - 100.0), 0.01);
    QCOMPARE_LE(std::abs(MoneyRates::convert(100.0, QStringLiteral("USD"), QStringLiteral("AUD")) - 152.0), 0.01);
    QCOMPARE_LE(std::abs(MoneyRates::convert(100.0, QStringLiteral("USD"), QStringLiteral("JPY")) - 14800.0), 0.1);
    QCOMPARE_LE(std::abs(MoneyRates::convert(100.0, QStringLiteral("USD"), QStringLiteral("MXN")) - 1950.0), 0.1);
    // EUR -> JPY (100 EUR = 110 USD = 16280 JPY)
    QCOMPARE_LE(std::abs(MoneyRates::convert(100.0, QStringLiteral("EUR"), QStringLiteral("JPY")) - 16280.0), 0.5);
    // Same currency
    QCOMPARE(MoneyRates::convert(42.0, QStringLiteral("CHF"), QStringLiteral("chf")), 42.0);
    // Edge cases
    QCOMPARE(MoneyRates::convert(0.0, QStringLiteral("USD"), QStringLiteral("EUR")), 0.0);
    QCOMPARE(MoneyRates::convert(-5.0, QStringLiteral("USD"), QStringLiteral("EUR")), 0.0);
    QCOMPARE(MoneyRates::convert(10.0, QString(), QStringLiteral("USD")), 0.0);
    QCOMPARE(MoneyRates::convert(10.0, QStringLiteral("ZZZ"), QStringLiteral("USD")), 0.0);
    QCOMPARE(MoneyRates::convertToUsd(0.0, QStringLiteral("EUR")), 0.0);
    QCOMPARE(MoneyRates::convertToUsd(10.0, QString()), 0.0);
    QCOMPARE(MoneyRates::convertFromUsd(0.0, QStringLiteral("EUR")), 0.0);
    QCOMPARE(MoneyRates::convertFromUsd(10.0, QString()), 0.0);
    QCOMPARE(MoneyRates::convertFromUsd(10.0, QStringLiteral("ZZZ")), 0.0);
    QCOMPARE(MoneyRates::convertFromUsd(10.0, QStringLiteral("USD")), 10.0);

    // Live quote override for CHF
    CurrencyConverterService::instance()->applyLiveQuotes(
        QJsonObject{{QStringLiteral("CHF"), QJsonObject{{QStringLiteral("per_usd"), 0.90}}}});
    QCOMPARE_LE(std::abs(MoneyRates::convert(100.0, QStringLiteral("USD"), QStringLiteral("CHF")) - 90.0), 0.01);
    CurrencyConverterService::instance()->clearLiveQuotes();

    // Tip customs across all 8 currencies
    QCOMPARE(MoneyRates::suggestedTip(0.0, QStringLiteral("EUR"), QStringLiteral("taxi")), 0.0);
    QCOMPARE(MoneyRates::suggestedTip(1000.0, QStringLiteral("JPY"), QStringLiteral("dining")), 0.0);
    QVERIFY(MoneyRates::tipEtiquette(QStringLiteral("JPY"), QStringLiteral("dining")).contains(QStringLiteral("Japan")));
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(100.0, QStringLiteral("CAD"), QStringLiteral("taxi")) - 15.0), 0.01);
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(100.0, QStringLiteral("CAD"), QStringLiteral("dining")) - 15.0), 0.01);
    QCOMPARE(MoneyRates::suggestedTip(100.0, QStringLiteral("CAD"), QStringLiteral("unknown")), 0.0);
    QVERIFY(!MoneyRates::tipEtiquette(QStringLiteral("CAD"), QStringLiteral("taxi")).isEmpty());
    QVERIFY(!MoneyRates::tipEtiquette(QStringLiteral("CAD"), QStringLiteral("dining")).isEmpty());
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(100.0, QStringLiteral("MXN"), QStringLiteral("taxi")) - 10.0), 0.01);
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(100.0, QStringLiteral("MXN"), QStringLiteral("dining")) - 12.0), 0.01);
    QCOMPARE(MoneyRates::suggestedTip(100.0, QStringLiteral("MXN"), QStringLiteral("other")), 0.0);
    QVERIFY(!MoneyRates::tipEtiquette(QStringLiteral("MXN"), QStringLiteral("taxi")).isEmpty());
    QVERIFY(!MoneyRates::tipEtiquette(QStringLiteral("MXN"), QStringLiteral("dining")).isEmpty());
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(14.25, QStringLiteral("CHF"), QStringLiteral("taxi")) - 0.75), 0.01);
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(15.00, QStringLiteral("CHF"), QStringLiteral("taxi")) - 1.00), 0.01);
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(100.0, QStringLiteral("CHF"), QStringLiteral("dining")) - 5.0), 0.01);
    QCOMPARE(MoneyRates::suggestedTip(100.0, QStringLiteral("CHF"), QStringLiteral("other")), 0.0);
    QVERIFY(!MoneyRates::tipEtiquette(QStringLiteral("CHF"), QStringLiteral("taxi")).isEmpty());
    QVERIFY(!MoneyRates::tipEtiquette(QStringLiteral("CHF"), QStringLiteral("dining")).isEmpty());
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(22.40, QStringLiteral("AUD"), QStringLiteral("taxi")) - 0.60), 0.01);
    QCOMPARE_LE(std::abs(MoneyRates::suggestedTip(100.0, QStringLiteral("AUD"), QStringLiteral("dining")) - 10.0), 0.01);
    QCOMPARE(MoneyRates::suggestedTip(100.0, QStringLiteral("AUD"), QStringLiteral("other")), 0.0);
    QVERIFY(!MoneyRates::tipEtiquette(QStringLiteral("AUD"), QStringLiteral("taxi")).isEmpty());
    QVERIFY(!MoneyRates::tipEtiquette(QStringLiteral("AUD"), QStringLiteral("dining")).isEmpty());
    QCOMPARE(MoneyRates::suggestedTip(100.0, QStringLiteral("ZZZ"), QStringLiteral("dining")), 0.0);
    QVERIFY(MoneyRates::tipEtiquette(QStringLiteral("ZZZ"), QStringLiteral("dining")).isEmpty());
}

void TstMoneyBudgetSettle::settleServiceHandlesCoupleEvenSoloAndExplicitParticipantSplits()
{
    // 1. Couple split: Kelby pays 85.00 USD -> Clint owes Kelby 42.50 USD
    ExpenseEntry coupleDinner;
    coupleDinner.id = QStringLiteral("exp000000000010");
    coupleDinner.amount = 85.0;
    coupleDinner.currency = QStringLiteral("USD");
    coupleDinner.paidBy = QStringLiteral("Kelby");
    coupleDinner.splitRule = QStringLiteral("couple");

    SettleUpSummary s1 = MoneySettleService::compute({coupleDinner});
    QCOMPARE(s1.lines, QStringList({QStringLiteral("Clint owes Kelby 42.50 USD")}));

    // When Clint pays an equal 85.00 USD couple expense, net balances cancel out.
    ExpenseEntry coupleTaxi = coupleDinner;
    coupleTaxi.id = QStringLiteral("exp000000000011");
    coupleTaxi.paidBy = QStringLiteral("Clint");
    SettleUpSummary s2 = MoneySettleService::compute({coupleDinner, coupleTaxi});
    QVERIFY(s2.lines.isEmpty());

    // 2. Solo personal expense produces zero debt; solo paid for another participant creates direct debt.
    ExpenseEntry soloSelf;
    soloSelf.id = QStringLiteral("exp000000000012");
    soloSelf.amount = 30.0;
    soloSelf.currency = QStringLiteral("USD");
    soloSelf.paidBy = QStringLiteral("Jill");
    soloSelf.splitRule = QStringLiteral("solo");
    QVERIFY(MoneySettleService::compute({soloSelf}).lines.isEmpty());

    ExpenseEntry soloForOther = soloSelf;
    soloForOther.participants = {QStringLiteral("Dawnell")};
    SettleUpSummary s3 = MoneySettleService::compute({soloForOther});
    QCOMPARE(s3.lines, QStringList({QStringLiteral("Dawnell owes Jill 30.00 USD")}));

    // 3. Multi-currency 4-person even split + explicit participants + untagged legacy row ignored.
    ExpenseEntry untagged;
    untagged.id = QStringLiteral("exp000000000013");
    untagged.amount = 50.0;
    untagged.currency = QStringLiteral("EUR"); // 55 USD, no paidBy

    ExpenseEntry invalidAmt;
    invalidAmt.id = QStringLiteral("exp000000000014");
    invalidAmt.amount = 0.0;
    invalidAmt.currency = QStringLiteral("USD");
    invalidAmt.paidBy = QStringLiteral("Kelby");

    ExpenseEntry badCurr;
    badCurr.id = QStringLiteral("exp000000000015");
    badCurr.amount = 20.0;
    badCurr.currency = QStringLiteral("ZZZ");
    badCurr.paidBy = QStringLiteral("Kelby");

    // 80 GBP = 100.00 USD at 1.25 usd_per_unit, even across 4 -> 25 USD each
    ExpenseEntry gbpTour;
    gbpTour.id = QStringLiteral("exp000000000016");
    gbpTour.amount = 80.0;
    gbpTour.currency = QStringLiteral("GBP");
    gbpTour.paidBy = QStringLiteral("Kelby");
    gbpTour.splitRule = QStringLiteral("even");

    // 20 EUR = 22.00 USD at 1.10 usd_per_unit, explicit participants Kelby & Clint -> 11 USD each
    ExpenseEntry eurDrinks;
    eurDrinks.id = QStringLiteral("exp000000000017");
    eurDrinks.amount = 20.0;
    eurDrinks.currency = QStringLiteral("EUR");
    eurDrinks.paidBy = QStringLiteral("Clint");
    eurDrinks.participants = {QStringLiteral("Kelby"), QStringLiteral("Clint")};

    SettleUpSummary s4 = MoneySettleService::compute({untagged, invalidAmt, badCurr, gbpTour, eurDrinks});
    // Total USD includes untagged (55) + gbpTour (100) + eurDrinks (22) = 177.00
    QCOMPARE_LE(std::abs(s4.totalUsd - 177.0), 0.01);
    // Kelby paid 100, share = 25 + 11 = 36 -> net +64
    // Jill paid 0, share = 25 -> net -25
    // Dawnell paid 0, share = 25 -> net -25
    // Clint paid 22, share = 25 + 11 = 36 -> net -14
    QCOMPARE(s4.transfers.size(), 3);
    QVERIFY(s4.lines.contains(QStringLiteral("Dawnell owes Kelby 25.00 USD")));
    QVERIFY(s4.lines.contains(QStringLiteral("Jill owes Kelby 25.00 USD")));
    QVERIFY(s4.lines.contains(QStringLiteral("Clint owes Kelby 14.00 USD")));

    // Extra non-couple guest in couple mode is included cleanly
    ExpenseEntry guestCouple;
    guestCouple.id = QStringLiteral("exp000000000018");
    guestCouple.amount = 90.0;
    guestCouple.currency = QStringLiteral("USD");
    guestCouple.paidBy = QStringLiteral("Alex");
    guestCouple.splitRule = QStringLiteral("couple");
    SettleUpSummary s5 = MoneySettleService::compute(
        {guestCouple},
        {QStringLiteral("Kelby"), QStringLiteral("Jill"), QStringLiteral("Clint"), QStringLiteral("Dawnell"), QStringLiteral("Alex")});
    QCOMPARE(s5.transfers.size(), 2);
}

void TstMoneyBudgetSettle::cruiseBudgetEvaluatesCategoriesObcBreakEvenAndEuVat()
{
    QCOMPARE(CruiseBudgetService::normalizeCategory(QStringLiteral(" DINING ")), QStringLiteral("dining"));
    QCOMPARE(CruiseBudgetService::normalizeCategory(QStringLiteral("mystery")), QStringLiteral("other"));

    // 1. Budget & OBC evaluation: empty, under, near (>=90%), and over (>100%)
    BudgetEvaluation emptyEval = CruiseBudgetService::evaluateBudget({}, {}, 0.0);
    QCOMPARE(emptyEval.budgetSummaryLine, QStringLiteral("Spent 0.00 USD \u00b7 No budget set"));
    QCOMPARE(emptyEval.obcSummaryLine, QStringLiteral("OBC: 0.00 USD credit"));

    ExpenseEntry eDining;
    eDining.amount = 92.0;
    eDining.currency = QStringLiteral("USD");
    eDining.category = QStringLiteral("dining");

    ExpenseEntry eOnboard;
    eOnboard.amount = 150.0;
    eOnboard.currency = QStringLiteral("USD");
    eOnboard.category = QStringLiteral("onboard");

    QMap<QString, double> limits;
    limits.insert(QStringLiteral("dining"), 100.0);
    limits.insert(QStringLiteral("onboard"), 150.0);

    BudgetEvaluation nearEval = CruiseBudgetService::evaluateBudget({eDining, eOnboard}, limits, 200.0);
    QVERIFY(nearEval.nearLimit);
    QVERIFY(!nearEval.overLimit);
    QCOMPARE_LE(std::abs(nearEval.obcRemainingUsd - 50.0), 0.01);
    QVERIFY(nearEval.obcSummaryLine.contains(QStringLiteral("50.00 USD left of 200.00 USD")));

    // Push onboard spend over budget and over OBC
    ExpenseEntry eSpa;
    eSpa.amount = 100.0;
    eSpa.currency = QStringLiteral("EUR"); // 110 USD
    eSpa.category = QStringLiteral("onboard");

    BudgetEvaluation overEval = CruiseBudgetService::evaluateBudget({eDining, eOnboard, eSpa}, limits, 200.0);
    QVERIFY(overEval.overLimit);
    QVERIFY(overEval.budgetSummaryLine.contains(QStringLiteral("over")));
    QVERIFY(overEval.obcSummaryLine.contains(QStringLiteral("60.00 USD net charge")));

    // 2. Drink Package Break-Even: saves, pay-per-drink saves, and exact break-even
    DrinkPackageInput heavy;
    heavy.voyageDays = 7;
    heavy.partyCount = 2;
    heavy.dailyPackageCostPerPersonUsd = 28.50; // 399 USD total
    heavy.cocktailsPerDay = 2.0; // 30
    heavy.winePerDay = 1.0;      // 12
    heavy.beerPerDay = 0.0;
    heavy.coffeeSodaPerDay = 0.0;
    // Menu 42 * 1.20 = 50.40/day * 14 = 705.60 -> saves 307 USD
    DrinkPackageResult heavyRes = CruiseBudgetService::evaluateDrinkPackage(heavy);
    QCOMPARE(heavyRes.verdictLine, QStringLiteral("Package saves 307 USD"));

    DrinkPackageInput light = heavy;
    light.cocktailsPerDay = 0.0;
    light.winePerDay = 1.0; // 12 * 1.20 = 14.40/day * 14 = 201.60 vs 399 -> pay per drink saves 197 USD
    DrinkPackageResult lightRes = CruiseBudgetService::evaluateDrinkPackage(light);
    QCOMPARE(lightRes.verdictLine, QStringLiteral("Pay per drink saves 197 USD"));

    DrinkPackageInput evenDrink;
    evenDrink.voyageDays = 5;
    evenDrink.partyCount = 2;
    evenDrink.dailyPackageCostPerPersonUsd = 18.0; // 180 USD
    evenDrink.cocktailsPerDay = 1.0; // 15 * 1.20 = 18.0/day -> 180 USD
    evenDrink.winePerDay = 0.0;
    evenDrink.beerPerDay = 0.0;
    evenDrink.coffeeSodaPerDay = 0.0;
    QCOMPARE(CruiseBudgetService::evaluateDrinkPackage(evenDrink).verdictLine,
             QStringLiteral("Break-even at 180 USD"));

    // 3. Specialty Dining, Wi-Fi Upgrade, and Daily Service Charges
    DiningWifiInput dw;
    dw.voyageDays = 7;
    dw.partyCount = 2;
    dw.specialtyMeals = 2;
    dw.diningPackagePerPersonUsd = 40.0; // 80 total vs 2*60*2 = 240 -> saves 160 USD
    dw.alaCarteMealUsd = 60.0;
    dw.wifiUpgradePerDayUsd = 20.0; // 280 total
    dw.dailyWifiMinutes = 20;       // 140 min <= 150 included -> 0 pay-go -> included saves 280 USD
    dw.includedFreeAtSeaMinutes = 150;
    dw.payPerMinuteUsd = 0.75;
    dw.dailyServiceChargePerPersonUsd = 20.0; // 280.00 USD
    DiningWifiResult dwRes = CruiseBudgetService::evaluateDiningAndWifi(dw);
    QCOMPARE(dwRes.diningVerdictLine, QStringLiteral("Dining package saves 160 USD"));
    QCOMPARE(dwRes.wifiVerdictLine, QStringLiteral("Included minutes save 280 USD"));
    QCOMPARE(dwRes.serviceChargeTotalUsd, 280.0);
    QVERIFY(dwRes.serviceChargeLine.contains(QStringLiteral("280.00 USD")));

    // Flip dining & Wi-Fi directions + break-evens
    dw.specialtyMeals = 0;
    dw.dailyWifiMinutes = 90; // 630 min - 150 = 480 * 0.75 * 2 = 720 vs 280 -> upgrade saves 440
    DiningWifiResult dwFlip = CruiseBudgetService::evaluateDiningAndWifi(dw);
    QCOMPARE(dwFlip.diningVerdictLine, QStringLiteral("Pay per meal saves 80 USD"));
    QCOMPARE(dwFlip.wifiVerdictLine, QStringLiteral("Wi-Fi upgrade saves 440 USD"));

    dw.specialtyMeals = 1;
    dw.diningPackagePerPersonUsd = 60.0;
    dw.alaCarteMealUsd = 60.0;
    dw.wifiUpgradePerDayUsd = 0.0;
    dw.dailyWifiMinutes = 0;
    DiningWifiResult dwTie = CruiseBudgetService::evaluateDiningAndWifi(dw);
    QCOMPARE(dwTie.diningVerdictLine, QStringLiteral("Dining break-even at 120 USD"));
    QCOMPARE(dwTie.wifiVerdictLine, QStringLiteral("Wi-Fi break-even at 0 USD"));

    // 4. EU Waters VAT Advisory: closed-loop EU vs non-EU exemption vs outside EU
    const QVector<DayRow> medAllEu = {
        makeDay(QDate(2026, 6, 1), QStringLiteral("embark"), QStringLiteral("Barcelona"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 6, 2), QStringLiteral("port"), QStringLiteral("Marseille"), QStringLiteral("France")),
        makeDay(QDate(2026, 6, 3), QStringLiteral("sea"), QStringLiteral("Mediterranean"), QString()),
        makeDay(QDate(2026, 6, 4), QStringLiteral("port"), QStringLiteral("Naples"), QStringLiteral("Italy")),
        makeDay(QDate(2026, 6, 5), QStringLiteral("disembark"), QStringLiteral("Barcelona"), QStringLiteral("Spain")),
    };
    const EuVatAdvisory euOnly = CruiseBudgetService::evaluateEuVat(medAllEu);
    QCOMPARE(euOnly.status, EuVatStatus::ExclusiveEuWaters);
    QVERIFY(euOnly.appliesVoyageWide);
    QVERIFY(euOnly.advisoryLine.contains(QStringLiteral("10%")));
    QVERIFY(euOnly.advisoryLine.contains(QStringLiteral("21%")));

    // Escape transatlantic includes USA, Canada, Gibraltar, and Melilla -> exempt from voyage-wide EU VAT
    const EuVatAdvisory escapeVat = CruiseBudgetService::evaluateEuVat(tptest::escapeDays());
    QCOMPARE(escapeVat.status, EuVatStatus::ExemptViaNonEuStop);
    QVERIFY(!escapeVat.appliesVoyageWide);
    QVERIFY(escapeVat.advisoryLine.contains(QStringLiteral("exempt")));

    // Gibraltar stop inside an otherwise Spanish/Portuguese cruise also breaks exclusive EU VAT
    const QVector<DayRow> gibStop = {
        makeDay(QDate(2026, 6, 1), QStringLiteral("embark"), QStringLiteral("Barcelona"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 6, 2), QStringLiteral("port"), QStringLiteral("Gibraltar"), QStringLiteral("Gibraltar")),
        makeDay(QDate(2026, 6, 3), QStringLiteral("disembark"), QStringLiteral("Lisbon"), QStringLiteral("Portugal")),
    };
    QCOMPARE(CruiseBudgetService::evaluateEuVat(gibStop).status, EuVatStatus::ExemptViaNonEuStop);

    // North American itinerary -> NoEuCalls
    const QVector<DayRow> northAmerica = {
        makeDay(QDate(2026, 7, 1), QStringLiteral("embark"), QStringLiteral("Boston"), QStringLiteral("USA")),
        makeDay(QDate(2026, 7, 2), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
    };
    const EuVatAdvisory naVat = CruiseBudgetService::evaluateEuVat(northAmerica);
    QCOMPARE(naVat.status, EuVatStatus::NoEuCalls);
    QVERIFY(!naVat.appliesVoyageWide);
}

void TstMoneyBudgetSettle::viewModelIntegratesDetailedExpensesCashReconciliationAndPersistence()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dbPath = dir.filePath(QStringLiteral("expenses.sqlite"));
    const QString statePath = dir.filePath(QStringLiteral("money_state.json"));

    ExpenseStore store;
    store.setStoragePath(dbPath);
    store.clear();

    FakeTripRepository fake;
    fake.setDayRows({
        makeDay(QDate(2026, 10, 4), QStringLiteral("port"), QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        makeDay(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
    });
    fake.setVisibleRow(makeDay(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")));

    {
        MoneyViewModel vm(&fake);
        vm.setExpenseStore(&store);
        vm.setStateStoragePath(statePath);
        QCOMPARE(vm.stateStoragePath(), statePath);
        vm.setActiveTripId(QStringLiteral("trp000000000099"));

        // Chrome & lists
        QCOMPARE(vm.supportedCurrencies().size(), 8);
        QCOMPARE(vm.expenseCategories().size(), 6);
        QCOMPARE(vm.travelerNames().size(), 4);
        QCOMPARE(vm.splitRuleChoices().size(), 3);
        QVERIFY(!vm.expensesHeaderLabel().isEmpty());
        QVERIFY(!vm.settleUpTitle().isEmpty());
        QVERIFY(!vm.addExpenseActionLabel().isEmpty());
        QVERIFY(!vm.cashToggleLabel().isEmpty());
        QVERIFY(!vm.activityCashLabel().isEmpty());
        QVERIFY(!vm.cashSpentLabel().isEmpty());
        QVERIFY(!vm.applyLabel().isEmpty());
        QVERIFY(!vm.recordLabel().isEmpty());
        QVERIFY(!vm.budgetCardTitle().isEmpty());
        QVERIFY(!vm.nclSectionTitle().isEmpty());
        QVERIFY(!vm.euVatSectionTitle().isEmpty());
        QVERIFY(!vm.exchangeWhyLine().isEmpty());
        QVERIFY(!vm.tipWhyLine().isEmpty());
        QCOMPARE(vm.billLabel(), QStringLiteral("Bill (EUR)"));
        QVERIFY(!vm.tipEtiquetteLine().isEmpty());

        // Exchange & Tip with new currencies
        vm.setBaseCurrency(QStringLiteral("USD"));
        vm.setTargetCurrency(QStringLiteral("CHF"));
        vm.setExchangeAmount(100.0);
        QCOMPARE(vm.convertedLine(), QStringLiteral("100.00 USD  =  88.00 CHF"));

        vm.setTipCurrency(QStringLiteral("JPY"));
        vm.setTipCategory(QStringLiteral("dining"));
        vm.setTipBill(2000.0);
        QCOMPARE(vm.tipLine(), QStringLiteral("Tip: 0.00 JPY"));
        QVERIFY(vm.tipEtiquetteLine().contains(QStringLiteral("Japan")));

        // 2 Portugal days -> base EUR cash is 194, all-EU itinerary -> EU VAT applies
        QCOMPARE(vm.totalEur(), 194);
        QVERIFY(vm.euVatAppliesVoyageWide());
        QVERIFY(vm.euVatAdvisoryLine().contains(QStringLiteral("10%")));

        // Add planned cash-only activity (+60 EUR -> 254 EUR) and record post-port spending
        vm.setPlannedActivityCash(QStringLiteral("EUR"), 60.0);
        QCOMPARE(vm.plannedActivityCashFor(QStringLiteral("EUR")), 60.0);
        QCOMPARE(vm.totalEur(), 254);
        const QVariantMap eurPlan = vm.currencyPlans().first().toMap();
        QCOMPARE(eurPlan.value(QStringLiteral("estimatedAmount")).toInt(), 254);
        QCOMPARE(eurPlan.value(QStringLiteral("guidanceRows")).toList().size(), 5);

        vm.recordCashSpent(QStringLiteral("EUR"), 100.0);
        vm.recordCashSpent(QStringLiteral("EUR"), 54.0);
        QCOMPARE(vm.cashSpentFor(QStringLiteral("EUR")), 154.0);
        QCOMPARE(vm.cashRemainingLine(QStringLiteral("EUR")),
                 QStringLiteral("Spent 154.00 EUR \u00b7 100.00 EUR left"));

        // Overspend check + direct setCashSpent reset
        vm.recordCashSpent(QStringLiteral("EUR"), 120.0);
        QCOMPARE(vm.cashRemainingLine(QStringLiteral("EUR")),
                 QStringLiteral("Spent 274.00 EUR \u00b7 20.00 EUR over"));
        vm.setCashSpent(QStringLiteral("EUR"), 54.0);
        QCOMPARE(vm.cashSpentFor(QStringLiteral("EUR")), 54.0);

        // Detailed expense entry (9-arg and 10-arg) + Settle-Up + Budget + OBC
        const QString idA = vm.addDetailedExpense(
            100.0, QStringLiteral("EUR"), QStringLiteral("Funchal Dinner"), QString(),
            QStringLiteral("dining"), QStringLiteral("Kelby"), QStringList(),
            true, QStringLiteral("/tmp/funchal_receipt.jpg"), QStringLiteral("couple"));
        QVERIFY(isPbRecordId(idA));

        // 9-arg invocation (default splitRule)
        const QString idB = vm.addDetailedExpense(
            80.0, QStringLiteral("USD"), QStringLiteral("Specialty Wine"), QStringLiteral("2026-10-06"),
            QStringLiteral("onboard"), QStringLiteral("Clint"),
            QStringList({QStringLiteral("Kelby"), QStringLiteral("Clint")}),
            false, QString());
        QVERIFY(isPbRecordId(idB));

        QCOMPARE(vm.expenseCount(), 2);
        const QVariantList expRows = vm.expenses();
        QVariantMap firstRow;
        for (const QVariant &v : expRows) {
            const QVariantMap row = v.toMap();
            if (row.value(QStringLiteral("id")).toString() == idA) {
                firstRow = row;
                break;
            }
        }
        QCOMPARE(firstRow.value(QStringLiteral("id")).toString(), idA);
        QCOMPARE(firstRow.value(QStringLiteral("dateIso")).toString(), QStringLiteral("2026-10-06"));
        QVERIFY(firstRow.value(QStringLiteral("hasReceipt")).toBool());
        QCOMPARE(firstRow.value(QStringLiteral("receiptBadge")).toString(), QStringLiteral("funchal_receipt.jpg"));
        QVERIFY(firstRow.value(QStringLiteral("metaLine")).toString().contains(QStringLiteral("receipt")));

        // 100 EUR = 110 USD couple (Clint owes 55); 80 USD Clint paid for Kelby+Clint (Kelby owes 40) -> net Clint owes Kelby 15.00 USD
        QVERIFY(vm.hasSettleUp());
        QCOMPARE(vm.settleUpLines(), QStringList({QStringLiteral("Clint owes Kelby 15.00 USD")}));
        QCOMPARE(vm.travelerBalances().size(), 4);

        // Budget & OBC & NCL break-even parameters
        vm.setCategoryBudgetUsd(QStringLiteral("dining"), 200.0);
        vm.setCategoryBudgetUsd(QStringLiteral("onboard"), 100.0);
        QCOMPARE(vm.categoryBudgetUsd(QStringLiteral("dining")), 200.0);
        QCOMPARE(vm.totalBudgetUsd(), 300.0);
        QCOMPARE_LE(std::abs(vm.totalActualUsd() - 190.0), 0.01);
        QCOMPARE(vm.categoryBudgetRows().size(), 6);

        vm.setObcCreditUsd(250.0);
        QCOMPARE(vm.obcCreditUsd(), 250.0);
        QCOMPARE_LE(std::abs(vm.obcRemainingUsd() - 170.0), 0.01);

        vm.setVoyageDays(12);
        vm.setPartyCount(4);
        vm.setDailyDrinkPackageUsd(28.50);
        vm.setCocktailsPerDay(3.0);
        vm.setWinePerDay(1.0);
        vm.setBeerPerDay(1.0);
        vm.setCoffeeSodaPerDay(2.0);
        vm.setSpecialtyMeals(3);
        vm.setDiningPackageUsd(60.0);
        vm.setAlaCarteMealUsd(65.0);
        vm.setWifiUpgradeDailyUsd(25.0);
        vm.setDailyWifiMinutes(60);
        vm.setIncludedWifiMinutes(150);
        vm.setDailyServiceChargeUsd(20.0);

        QVERIFY(vm.drinkPackageVerdictLine().startsWith(QStringLiteral("Package saves")));
        QVERIFY(!vm.drinkPackageDetailLine().isEmpty());
        QVERIFY(vm.voyagePartyLine().contains(QStringLiteral("12 days")));
        QVERIFY(!vm.drinkMixLine().isEmpty());
        QVERIFY(vm.diningVerdictLine().startsWith(QStringLiteral("Dining package saves")));
        QVERIFY(!vm.wifiVerdictLine().isEmpty());
        QVERIFY(vm.serviceChargeLine().contains(QStringLiteral("960.00 USD")));
        QVERIFY(!vm.diningWifiMixLine().isEmpty());

        // Isolate a second trip in money_state.json
        vm.setActiveTripId(QStringLiteral("trp000000000100"));
        QCOMPARE(vm.plannedActivityCashFor(QStringLiteral("EUR")), 0.0);
        QCOMPARE(vm.obcCreditUsd(), 0.0);
        vm.setObcCreditUsd(75.0);
    }

    // Reload a fresh MoneyViewModel from persisted money_state.json and verify both trips!
    MoneyViewModel reloaded(&fake);
    reloaded.setExpenseStore(&store);
    reloaded.setStateStoragePath(statePath);
    reloaded.setActiveTripId(QStringLiteral("trp000000000099"));

    QCOMPARE(reloaded.plannedActivityCashFor(QStringLiteral("EUR")), 60.0);
    QCOMPARE(reloaded.cashSpentFor(QStringLiteral("EUR")), 54.0);
    QCOMPARE(reloaded.totalEur(), 254);
    QCOMPARE(reloaded.categoryBudgetUsd(QStringLiteral("dining")), 200.0);
    QCOMPARE(reloaded.obcCreditUsd(), 250.0);
    QCOMPARE(reloaded.voyageDays(), 12);
    QCOMPARE(reloaded.partyCount(), 4);
    QCOMPARE(reloaded.cocktailsPerDay(), 3.0);
    QCOMPARE(reloaded.coffeeSodaPerDay(), 2.0);
    QCOMPARE(reloaded.specialtyMeals(), 3);
    QCOMPARE(reloaded.dailyWifiMinutes(), 60);

    // Clearing planned activity cash & category budget with 0 removes override cleanly
    reloaded.setPlannedActivityCash(QStringLiteral("EUR"), 0.0);
    QCOMPARE(reloaded.totalEur(), 194);
    reloaded.setCategoryBudgetUsd(QStringLiteral("dining"), 0.0);
    QCOMPARE(reloaded.categoryBudgetUsd(QStringLiteral("dining")), 0.0);
    reloaded.setCashSpent(QStringLiteral("EUR"), 0.0);
    QCOMPARE(reloaded.cashSpentFor(QStringLiteral("EUR")), 0.0);

    // Guard empty currency calls
    reloaded.setPlannedActivityCash(QString(), 25.0);
    reloaded.recordCashSpent(QString(), 10.0);
    reloaded.setCashSpent(QString(), 10.0);
    QCOMPARE(reloaded.plannedActivityCashFor(QString()), 0.0);
    QCOMPARE(reloaded.cashSpentFor(QString()), 0.0);
    QVERIFY(reloaded.cashRemainingLine(QString()).isEmpty());

    // Second trip state also persisted
    reloaded.setActiveTripId(QStringLiteral("trp000000000100"));
    QCOMPARE(reloaded.obcCreditUsd(), 75.0);
    // Auto-derived voyageDays when no override is set on trp000000000100 (2 repo days -> 1 night)
    QCOMPARE(reloaded.voyageDays(), 1);
    fake.setDayRows({makeDay(QDate(2026, 10, 4), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada"))});
    fake.emitChanged();
    QCOMPARE(reloaded.voyageDays(), 1);
    fake.setDayRows({});
    fake.emitChanged();
    QCOMPARE(reloaded.voyageDays(), 7);
}

QTEST_MAIN(TstMoneyBudgetSettle)
#include "tst_money_budget_settle.moc"
