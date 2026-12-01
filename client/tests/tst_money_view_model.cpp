#include <QtTest>
#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantList>

#include "money/money_view_model.h"
#include "fake/FakeTripRepository.h"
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
    void testSingletonCreateAndSetRepo();
    void goldenVectorsMatchThePack();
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
    MoneyViewModel model;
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
}

void TstMoneyViewModel::testSingletonCreateAndSetRepo()
{
    bool hookCalled = false;
    MoneyViewModel::setCreateAttach([](MoneyViewModel *) {
        // test hook
    });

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
            const QJsonObject day = dayRow.toObject();
            days.append(day(QDate(2026, 9, 28),
                            day.value(QStringLiteral("kind")).toString(),
                            day.value(QStringLiteral("port_name")).toString(),
                            day.value(QStringLiteral("country")).toString()));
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

QTEST_MAIN(TstMoneyViewModel)
#include "tst_money_view_model.moc"
