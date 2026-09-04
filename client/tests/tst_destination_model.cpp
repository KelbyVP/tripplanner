// TDD 01 step 3.8, gap S23. The QML singleton `Destinations` is a projection of
// the C++ table now, not a hand-written QML list. These cases pin the shape QML
// reads, so a field rename fails here rather than painting a blank nav bar.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "DestinationCatalogue.h"
#include "DestinationModel.h"

class TstDestinationModel : public QObject
{
    Q_OBJECT

private slots:
    void tabsProjectEveryColumnQmlReads();
    void tabsAreInBarOrder();
    void destinationsCarryTheirShortcutOrdinal();
    void tabOfAnUnknownIdIsToday();
    void hasIsTrueOnlyForATab();
    void indexOfIsTheBarPosition();
    void tabForDestinationIsEmptyForMoney();
    void projectionMatchesTheCatalogue();
};

void TstDestinationModel::tabsProjectEveryColumnQmlReads()
{
    DestinationModel model(nullptr);
    const QVariantList tabs = model.tabs();
    QCOMPARE(tabs.size(), DestinationCatalogue::tabs().size());
    const QVariantMap first = tabs.first().toMap();
    // JillBottomNav reads id and label; AppFrame reads page and stubLine.
    QCOMPARE(first.value(QStringLiteral("id")).toString(), QStringLiteral("today"));
    QCOMPARE(first.value(QStringLiteral("label")).toString(), QStringLiteral("Today"));
    QCOMPARE(first.value(QStringLiteral("page")).toString(), QStringLiteral("today"));
    QCOMPARE(first.value(QStringLiteral("stubLine")).toString(), QString());
    QCOMPARE(first.value(QStringLiteral("destination")).toString(),
             QStringLiteral("today"));
}

void TstDestinationModel::tabsAreInBarOrder()
{
    DestinationModel model(nullptr);
    QStringList ids;
    for (const QVariant &tab : model.tabs())
        ids.append(tab.toMap().value(QStringLiteral("id")).toString());
    QCOMPARE(ids, DestinationCatalogue::tabIds());
}

void TstDestinationModel::destinationsCarryTheirShortcutOrdinal()
{
    DestinationModel model(nullptr);
    const QVariantList rows = model.destinations();
    QCOMPARE(rows.size(), 5);
    QCOMPARE(rows.at(3).toMap().value(QStringLiteral("id")).toString(),
             QStringLiteral("money"));
    QCOMPARE(rows.at(3).toMap().value(QStringLiteral("ordinal")).toInt(), 4);
    QCOMPARE(rows.at(3).toMap().value(QStringLiteral("label")).toString(),
             QStringLiteral("Money"));
}

void TstDestinationModel::tabOfAnUnknownIdIsToday()
{
    DestinationModel model(nullptr);
    QCOMPARE(model.tabOf(QStringLiteral("leaveby"))
                 .value(QStringLiteral("id"))
                 .toString(),
             QStringLiteral("today"));
}

void TstDestinationModel::hasIsTrueOnlyForATab()
{
    DestinationModel model(nullptr);
    QVERIFY(model.has(QStringLiteral("pack")));
    QVERIFY(!model.has(QStringLiteral("leaveby")));
    QVERIFY(!model.has(QStringLiteral("screening")));
}

void TstDestinationModel::indexOfIsTheBarPosition()
{
    DestinationModel model(nullptr);
    QCOMPARE(model.indexOf(QStringLiteral("memories")), 3);
    QCOMPARE(model.indexOf(QStringLiteral("capture")), 0);
}

void TstDestinationModel::tabForDestinationIsEmptyForMoney()
{
    DestinationModel model(nullptr);
    QCOMPARE(model.tabForDestination(QStringLiteral("money")), QString());
    QCOMPARE(model.tabForDestination(QStringLiteral("plan")),
             QStringLiteral("ports"));
}

void TstDestinationModel::projectionMatchesTheCatalogue()
{
    // The model must not hold a second copy of the table. Every projected row
    // has to come back to the catalogue row of the same id.
    DestinationModel model(nullptr);
    for (const QVariant &tab : model.tabs()) {
        const QVariantMap row = tab.toMap();
        const TabRow source =
            DestinationCatalogue::tabById(row.value(QStringLiteral("id")).toString());
        QCOMPARE(row.value(QStringLiteral("label")).toString(), source.label);
        QCOMPARE(row.value(QStringLiteral("page")).toString(), source.page);
        QCOMPARE(row.value(QStringLiteral("stubLine")).toString(), source.stubLine);
        QCOMPARE(row.value(QStringLiteral("destination")).toString(),
                 source.destination);
    }
}

QTEST_MAIN(TstDestinationModel)
#include "tst_destination_model.moc"
