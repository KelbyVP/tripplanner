#include <QtTest>
#include <QDate>
#include <QVariantList>

#include "money/money_view_model.h"
#include "fake/FakeTripRepository.h"

class TstMoneyViewModel : public QObject
{
    Q_OBJECT

private slots:
    void emptyTripHasNoForeignCashNeeds();
    void groupPortDestinationsByCurrency();
    void handlesEscapeFixture();
    void testNullRepoAndUsPortDay();
};

namespace {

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

QVector<DayRow> escapeDays()
{
    return {
        day(QDate(2026, 9, 26), QStringLiteral("embark"), QStringLiteral("New York"),
            QStringLiteral("USA")),
        day(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"),
            QString()),
        day(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"),
            QStringLiteral("Canada")),
        day(QDate(2026, 9, 29), QStringLiteral("port"), QStringLiteral("Sydney NS"),
            QStringLiteral("Canada")),
        day(QDate(2026, 9, 30), QStringLiteral("sea"),
            QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 1), QStringLiteral("sea"),
            QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 2), QStringLiteral("sea"),
            QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 3), QStringLiteral("sea"),
            QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 4), QStringLiteral("port"),
            QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        day(QDate(2026, 10, 5), QStringLiteral("sea"), QString(), QString()),
        day(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"),
            QStringLiteral("Portugal")),
        day(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Gibraltar"),
            QStringLiteral("UK territory")),
        day(QDate(2026, 10, 8), QStringLiteral("port"), QStringLiteral("Motril"),
            QStringLiteral("Spain")),
        day(QDate(2026, 10, 9), QStringLiteral("port"), QStringLiteral("Melilla"),
            QStringLiteral("Spain")),
        day(QDate(2026, 10, 10), QStringLiteral("port"), QStringLiteral("Ibiza"),
            QStringLiteral("Spain")),
        day(QDate(2026, 10, 11), QStringLiteral("port"),
            QStringLiteral("Palma de Mallorca"), QStringLiteral("Spain")),
        day(QDate(2026, 10, 12), QStringLiteral("disembark"),
            QStringLiteral("Barcelona"), QStringLiteral("Spain")),
    };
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
    QCOMPARE(model.totalGbp(), 100);
    QCOMPARE(model.totalEur(), 150); // 2 days * 75
    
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
    QCOMPARE(model.totalGbp(), 100); // 1 day
    QCOMPARE(model.totalEur(), 525); // 7 days * 75
    
    QVariantList plans = model.currencyPlans();
    // USA (USD), Canada (CAD), Portugal+Spain (EUR), UK territory (GBP)
    QCOMPARE(plans.size(), 4);
}

void TstMoneyViewModel::testNullRepoAndUsPortDay()
{
    MoneyViewModel nullModel(nullptr);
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
    QCOMPARE(model.totalGbp(), 100);
    QVERIFY(model.hasForeignCashNeeds());

    // Trigger onDaysChanged via repo update
    fake.setDayRows({});
    fake.emitChanged();
    QCOMPARE(model.totalGbp(), 0);
}

QTEST_MAIN(TstMoneyViewModel)
#include "tst_money_view_model.moc"
