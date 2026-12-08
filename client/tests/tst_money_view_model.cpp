#include <QtTest>
#include "SessionInstall.h"
#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantList>

#include "CurrencyConverterService.h"
#include "ExpenseStore.h"
#include "RecordId.h"
#include "money/MoneyViewModel.h"
#include "fake/FakeTripRepository.h"
#include <QTemporaryDir>
#include "support/EscapeDays.h"

class TstMoneyViewModel : public QObject
{
    Q_OBJECT

private slots:
    void emptyTripHasNoForeignCashNeeds();
    void groupPortDestinationsByCurrency();
    void handlesEscapeFixture();
    void testNullRepoAndUsPortDay();
    void testEmptyLineProperty();
    void testBreakdownKeysAndPortDays();
    void formattedLinesMatchTheCards();
    void testSingletonCreateAndSetRepo();
    void goldenVectorsMatchThePack();
    void everyUnitMultipliesByItsOwnRule();
    void daysWithNoUsableCountryOrInTheHomeCurrencyAddNoCashNeed();
    void theTipCurrencyAnnouncesOnlyWhenItChanges();
    void expenseLedgerIsolatesActiveTripAndUpdatesTotalsOnLiveRates();
};

namespace {
QVector<DayRow> escapeDays()
{
    return tptest::escapeDays();
}


DayRow day(const QDate &date, const QString &kind, const QString &portName,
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

void TstMoneyViewModel::emptyTripHasNoForeignCashNeeds()
{
    FakeTripRepository fake;
    fake.setDayRows({});
    MoneyViewModel model(&fake);
    
    QVERIFY(!model.hasForeignCashNeeds());
    QCOMPARE(model.totalGbp(), 0);
    QCOMPARE(model.totalEur(), 0);
    QVERIFY(model.currencyPlans().isEmpty());
}

void TstMoneyViewModel::groupPortDestinationsByCurrency()
{
    FakeTripRepository fake;
    fake.setDayRows({
        day(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
        day(QDate(2026, 10, 4), QStringLiteral("port"), QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        day(QDate(2026, 10, 8), QStringLiteral("port"), QStringLiteral("Motril"), QStringLiteral("Spain")),
        day(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Gibraltar"), QStringLiteral("UK territory"))
    });
    
    MoneyViewModel model(&fake);
    
    QVERIFY(model.hasForeignCashNeeds());
    QCOMPARE(model.totalGbp(), 85);
    QCOMPARE(model.totalEur(), 234);
    
    QVariantList plans = model.currencyPlans();
    QCOMPARE(plans.size(), 3); // CAD, EUR, GBP
    
    bool foundGbp = false;
    bool foundEur = false;
    for (const QVariant &p : plans) {
        QVariantMap pm = p.toMap();
        QString curr = pm["currencyCode"].toString();
        if (curr == "GBP") {
            foundGbp = true;
            QStringList ports = pm["portNames"].toStringList();
            QVERIFY(ports.contains("Gibraltar"));
        } else if (curr == "EUR") {
            foundEur = true;
            QStringList ports = pm["portNames"].toStringList();
            QVERIFY(ports.contains("Ponta Delgada"));
            QVERIFY(ports.contains("Motril"));
        }
    }
    
    QVERIFY(foundGbp);
    QVERIFY(foundEur);
}

void TstMoneyViewModel::handlesEscapeFixture()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    
    MoneyViewModel model(&fake);
    
    QVERIFY(model.hasForeignCashNeeds());
    QCOMPARE(model.totalGbp(), 85);
    QCOMPARE(model.totalEur(), 579);
    
    QVariantList plans = model.currencyPlans();
    // USA (USD) is filtered out; foreign cash plans are CAD, EUR, GBP (size 3)
    QCOMPARE(plans.size(), 3);
    for (const QVariant &p : plans) {
        QVariantMap pm = p.toMap();
        QVERIFY(pm["currencyCode"].toString() != "USD");
    }
}

void TstMoneyViewModel::testNullRepoAndUsPortDay()
{
    MoneyViewModel nullModel(static_cast<ITripRepository *>(nullptr));
    QCOMPARE(nullModel.totalGbp(), 0);
    QCOMPARE(nullModel.totalEur(), 0);
    QVERIFY(!nullModel.hasForeignCashNeeds());
    QVERIFY(nullModel.currencyPlans().isEmpty());

    FakeTripRepository fake;
    fake.setDayRows({
        day(QDate(2026, 7, 1), "port", "Boston", "USA"),
        day(QDate(2026, 7, 2), "port", "Gibraltar", "Gibraltar")
    });

    MoneyViewModel model(&fake);
    QCOMPARE(model.totalGbp(), 85);
    QVERIFY(model.hasForeignCashNeeds());

    // Trigger onDaysChanged via repo update
    fake.setDayRows({});
    fake.emitChanged();
    QCOMPARE(model.totalGbp(), 0);
}

void TstMoneyViewModel::testEmptyLineProperty()
{
    MoneyViewModel model(static_cast<QObject *>(nullptr));
    QCOMPARE(model.emptyLine(), QStringLiteral("No foreign cash needed"));
}

void TstMoneyViewModel::testBreakdownKeysAndPortDays()
{
    FakeTripRepository fake;
    fake.setDayRows({
        day(QDate(2026, 10, 4), QStringLiteral("port"), QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        day(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal"))
    });

    MoneyViewModel model(&fake);
    QVariantList plans = model.currencyPlans();
    QCOMPARE(plans.size(), 1);

    QVariantMap plan = plans.first().toMap();
    QCOMPARE(plan["currencyCode"].toString(), QStringLiteral("EUR"));
    QCOMPARE(plan["currencySymbol"].toString(), QStringLiteral("€"));
    QCOMPARE(plan["portDays"].toInt(), 2);
    int est = plan["estimatedAmount"].toInt();
    QCOMPARE(est, 194);

    QVariantMap bd = plan["breakdown"].toMap();
    QVERIFY(bd.contains("tours"));
    QVERIFY(bd.contains("taxis"));
    QVERIFY(bd.contains("tips"));
    QVERIFY(bd.contains("reserve"));

    int tours = bd["tours"].toInt();
    int taxis = bd["taxis"].toInt();
    int tips = bd["tips"].toInt();
    int reserve = bd["reserve"].toInt();

    QCOMPARE(tours + taxis + tips + reserve, est);

    QCOMPARE(plan["targetLine"].toString(), QString(QStringLiteral("\u20ac")) + QString::number(est));
    QCOMPARE(plan["dayCountLine"].toString(), QStringLiteral("2 port days"));
    const QVariantList rows = plan["guidanceRows"].toList();
    QCOMPARE(rows.size(), 4);
    QVERIFY(rows.at(0).toString().startsWith(QStringLiteral("Markets:")));
    QVERIFY(rows.at(1).toString().startsWith(QStringLiteral("Taxis:")));
    QVERIFY(rows.at(2).toString().startsWith(QStringLiteral("Tips:")));
    QVERIFY(rows.at(3).toString().startsWith(QStringLiteral("Reserve:")));
}

void TstMoneyViewModel::formattedLinesMatchTheCards()
{
    MoneyViewModel model(static_cast<QObject *>(nullptr));
    QCOMPARE(model.tipLine(), QStringLiteral("Tip: 1.00 EUR"));
    QCOMPARE(model.totalLine(), QStringLiteral("Total: 36.00 EUR"));
    model.setTipCategory(QStringLiteral("dining"));
    QCOMPARE(model.tipLine(), QStringLiteral("Tip: 3.50 EUR"));
    QCOMPARE(model.totalLine(), QStringLiteral("Total: 38.50 EUR"));
    model.setTipBill(50);
    QCOMPARE(model.tipLine(), QStringLiteral("Tip: 5.00 EUR"));
    QCOMPARE(model.totalLine(), QStringLiteral("Total: 55.00 EUR"));
    QCOMPARE(model.rateSummaryLine(),
             QStringLiteral("Rate: 1 USD = 0.91 EUR \u00b7 0.80 GBP \u00b7 1.35 CAD"));
    QCOMPARE(model.convertedLine(), QStringLiteral("100.00 USD  =  90.91 EUR"));
    model.setExchangeAmount(50);
    model.swapExchangeCurrencies();
    QCOMPARE(model.convertedLine(), QStringLiteral("50.00 EUR  =  55.00 USD"));
}

void TstMoneyViewModel::testSingletonCreateAndSetRepo()
{
    SessionInstall::clear();

    MoneyViewModel *vm = MoneyViewModel::create(nullptr, nullptr);
    QVERIFY(vm != nullptr);

    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    vm->setTripRepository(&fake);
    QCOMPARE(vm->tripRepository(), &fake);
    QVERIFY(vm->hasForeignCashNeeds());
    QCOMPARE(vm->totalGbp(), 85);

    // Calling refresh delegates to repo
    vm->refresh();

    // Setting same repo does nothing
    vm->setTripRepository(&fake);
    QCOMPARE(vm->tripRepository(), &fake);

    // Setting nullptr repo clears state
    vm->setTripRepository(nullptr);
    QCOMPARE(vm->tripRepository(), nullptr);
    QCOMPARE(vm->totalGbp(), 0);
}

void TstMoneyViewModel::goldenVectorsMatchThePack()
{
    QFile file(QString::fromUtf8(TP_REPO_ROOT) + QStringLiteral("/kit/data/cash_defaults/vectors.json"));
    QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.fileName()));
    const QJsonArray cases = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("cases")).toArray();
    QVERIFY(!cases.isEmpty());
    for (const QJsonValue &row : cases) {
        const QJsonObject item = row.toObject();
        QVector<DayRow> days;
        for (const QJsonValue &dayRow : item.value(QStringLiteral("days")).toArray()) {
            const QJsonObject dayObj = dayRow.toObject();
            days.append(day(QDate(2026, 9, 28),
                            dayObj.value(QStringLiteral("kind")).toString(),
                            dayObj.value(QStringLiteral("port_name")).toString(),
                            dayObj.value(QStringLiteral("country")).toString()));
        }
        FakeTripRepository fake;
        fake.setDayRows(days);
        MoneyViewModel model(&fake);
        const QJsonObject totals = item.value(QStringLiteral("currency_totals")).toObject();
        QCOMPARE(model.totalGbp(), totals.value(QStringLiteral("GBP")).toInt());
        QCOMPARE(model.totalEur(), totals.value(QStringLiteral("EUR")).toInt());
        int cad = 0;
        for (const QVariant &plan : model.currencyPlans()) {
            const QVariantMap map = plan.toMap();
            if (map.value(QStringLiteral("currencyCode")).toString() == QLatin1String("CAD"))
                cad = map.value(QStringLiteral("estimatedAmount")).toInt();
        }
        QCOMPARE(cad, totals.value(QStringLiteral("CAD")).toInt());
    }
}

void TstMoneyViewModel::everyUnitMultipliesByItsOwnRule()
{
    auto line = [](const QString &unit, double amount) {
        QJsonObject o;
        o.insert(QStringLiteral("unit"), unit);
        o.insert(QStringLiteral("unit_amount"), amount);
        return o;
    };
    // Two people over three port days.
    QCOMPARE(MoneyViewModel::lineAmount(line(QStringLiteral("flat"), 10), 2, 3), 10.0);
    QCOMPARE(MoneyViewModel::lineAmount(line(QStringLiteral("per_person"), 10), 2, 3), 20.0);
    QCOMPARE(MoneyViewModel::lineAmount(line(QStringLiteral("per_port_day"), 10), 2, 3), 30.0);
    QCOMPARE(MoneyViewModel::lineAmount(line(QStringLiteral("per_person_per_port_day"), 10), 2, 3),
             60.0);
    // A line that names no unit is flat; an unknown unit is flat too.
    QJsonObject bare;
    bare.insert(QStringLiteral("unit_amount"), 7);
    QCOMPARE(MoneyViewModel::lineAmount(bare, 2, 3), 7.0);
    QCOMPARE(MoneyViewModel::lineAmount(line(QStringLiteral("per_moon"), 4), 2, 3), 4.0);
}

void TstMoneyViewModel::daysWithNoUsableCountryOrInTheHomeCurrencyAddNoCashNeed()
{
    FakeTripRepository fake;
    fake.setDayRows({
        day(QDate(2026, 7, 1), "port", "Nowhere", QString()),
        day(QDate(2026, 7, 2), "port", "Atlantis", "Atlantis"),
        day(QDate(2026, 7, 3), "port", "Boston", "United States"),
        day(QDate(2026, 7, 4), "port", "Boston", "  usa  ")
    });
    MoneyViewModel model(&fake);
    QVERIFY(!model.hasForeignCashNeeds());
    QVERIFY(model.currencyPlans().isEmpty());
    QCOMPARE(model.totalGbp(), 0);

    // The same country in a different case is still that country.
    fake.setDayRows({day(QDate(2026, 7, 5), "port", "Gibraltar", "GIBRALTAR")});
    fake.emitChanged();
    QVERIFY(model.hasForeignCashNeeds());
    QCOMPARE(model.totalGbp(), 85);
}

void TstMoneyViewModel::theTipCurrencyAnnouncesOnlyWhenItChanges()
{
    MoneyViewModel model(static_cast<ITripRepository *>(nullptr));
    QSignalSpy changed(&model, &MoneyViewModel::tipChanged);
    model.setTipCurrency(QStringLiteral("EUR")); // already EUR
    QCOMPARE(changed.count(), 0);
    model.setTipCurrency(QStringLiteral("GBP"));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(model.tipCurrency(), QStringLiteral("GBP"));
    model.setTipCurrency(QStringLiteral("GBP"));
    QCOMPARE(changed.count(), 1);
}

void TstMoneyViewModel::expenseLedgerIsolatesActiveTripAndUpdatesTotalsOnLiveRates()
{
    CurrencyConverterService::instance()->clearLiveQuotes();

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ExpenseStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("expenses.sqlite")));
    store.clear();

    MoneyViewModel model(static_cast<ITripRepository *>(nullptr));
    model.setExpenseStore(&store);
    model.setActiveTripId(QStringLiteral("trp000000000001"));

    QCOMPARE(model.expenseCount(), 0);
    QCOMPARE(model.expenseTotalLine(), QStringLiteral("0.00 USD"));

    const QString id1 = model.addExpense(50.0, QStringLiteral("EUR"), QStringLiteral("Tapas"),
                                         QStringLiteral("2026-10-08"));
    QVERIFY(isPbRecordId(id1));
    const QString id2 = model.addExpense(20.0, QStringLiteral("USD"), QStringLiteral("Taxi"),
                                         QStringLiteral("2026-10-09"));
    QVERIFY(isPbRecordId(id2));

    // 50 EUR = 55.00 USD at baseline 1.10 usd_per_unit, plus 20.00 USD = 75.00 USD
    QCOMPARE(model.expenseCount(), 2);
    QCOMPARE(model.expenseTotalLine(), QStringLiteral("75.00 USD"));

    // Isolate a second trip
    model.setActiveTripId(QStringLiteral("trp000000000002"));
    QCOMPARE(model.expenseCount(), 0);
    model.addExpense(15.0, QStringLiteral("GBP"), QStringLiteral("Coffee"), QStringLiteral("2026-10-10"));
    QCOMPARE(model.expenseCount(), 1);

    model.setActiveTripId(QStringLiteral("trp000000000001"));
    QCOMPARE(model.expenseCount(), 2);

    // Applying live EUR quote (1 USD = 1.00 EUR) notifies exchangeChanged + expensesChanged
    QSignalSpy exchangeSpy(&model, &MoneyViewModel::exchangeChanged);
    QSignalSpy expenseSpy(&model, &MoneyViewModel::expensesChanged);
    CurrencyConverterService::instance()->applyLiveQuotes(
        QJsonObject{{QStringLiteral("EUR"), QJsonObject{{QStringLiteral("per_usd"), 1.00}}}});
    QVERIFY(exchangeSpy.count() >= 1);
    QVERIFY(expenseSpy.count() >= 1);
    QVERIFY(model.rateSummaryLine().contains(QStringLiteral("1.00 EUR")));
    QCOMPARE(model.expenseTotalLine(), QStringLiteral("70.00 USD"));

    model.removeExpense(id1);
    QCOMPARE(model.expenseCount(), 1);
    QCOMPARE(model.expenseTotalLine(), QStringLiteral("20.00 USD"));

    CurrencyConverterService::instance()->clearLiveQuotes();
}

QTEST_MAIN(TstMoneyViewModel)
#include "tst_money_view_model.moc"
