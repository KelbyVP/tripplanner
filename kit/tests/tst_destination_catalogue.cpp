// TDD 01 step 3.8, gap S23. The destination table lived only in QML, so no
// ViewModel could read it and Ctrl+1..Ctrl+5 had nothing to bind. Two tables
// live here: the five app-spec 4.1 destinations, and the shipped nav rows that
// file under them. A new screen is a row, never a branch.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "DestinationCatalogue.h"

class TstDestinationCatalogue : public QObject
{
    Q_OBJECT

private slots:
    void listsTheFiveAppSpecDestinations();
    void ordinalsRunOneToFiveInOrder();
    void everyTabFilesUnderADestination();
    void shippedTabsAreTheFourOnScreen();
    void moneyHasNoTabAndSaysSo();
    void tabForDestinationResolvesTheOthers();
    void unknownDestinationReadsAsToday();
    void unknownTabReadsAsToday();
    void indexOfTabIsTheBarPosition();
    void hasTabIsFalseForAPageThatIsNotATab();
    void everyRowIsNamedOnce();
    void everyTabDeclaresAPage();
};

void TstDestinationCatalogue::listsTheFiveAppSpecDestinations()
{
    const QStringList expected{
        QStringLiteral("today"),
        QStringLiteral("plan"),
        QStringLiteral("prepare"),
        QStringLiteral("money"),
        QStringLiteral("memories"),
    };
    QCOMPARE(DestinationCatalogue::destinationIds(), expected);
    QCOMPARE(DestinationCatalogue::destinations().size(), 5);
}

void TstDestinationCatalogue::ordinalsRunOneToFiveInOrder()
{
    // app-spec 3.4 binds Ctrl+1..Ctrl+5 to these, in this order.
    int expected = 1;
    for (const DestinationRow &row : DestinationCatalogue::destinations()) {
        QCOMPARE(row.ordinal, expected);
        QVERIFY2(!row.label.isEmpty(), qPrintable(row.id));
        ++expected;
    }
    QCOMPARE(expected, 6);
}

void TstDestinationCatalogue::everyTabFilesUnderADestination()
{
    const QStringList ids = DestinationCatalogue::destinationIds();
    for (const TabRow &tab : DestinationCatalogue::tabs()) {
        QVERIFY2(ids.contains(tab.destination), qPrintable(tab.id));
    }
}

void TstDestinationCatalogue::shippedTabsAreTheFourOnScreen()
{
    const QStringList expected{
        QStringLiteral("today"),
        QStringLiteral("ports"),
        QStringLiteral("pack"),
        QStringLiteral("memories"),
    };
    QCOMPARE(DestinationCatalogue::tabIds(), expected);
}

void TstDestinationCatalogue::moneyHasNoTabAndSaysSo()
{
    // Money is an app-spec destination with no screen built. The table answers
    // with an empty string rather than pretending some other tab is Money.
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("money")),
             QString());
}

void TstDestinationCatalogue::tabForDestinationResolvesTheOthers()
{
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("today")),
             QStringLiteral("today"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("plan")),
             QStringLiteral("ports"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("prepare")),
             QStringLiteral("pack"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("memories")),
             QStringLiteral("memories"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("nope")),
             QString());
}

void TstDestinationCatalogue::unknownDestinationReadsAsToday()
{
    QCOMPARE(DestinationCatalogue::destinationById(QStringLiteral("nope")).id,
             QStringLiteral("today"));
    QCOMPARE(DestinationCatalogue::destinationById(QString()).id,
             QStringLiteral("today"));
    QCOMPARE(DestinationCatalogue::destinationById(QStringLiteral("money")).ordinal, 4);
}

void TstDestinationCatalogue::unknownTabReadsAsToday()
{
    // The shell resolves --page through this, so leaveby and capture must land
    // on Today rather than on a blank stack index.
    QCOMPARE(DestinationCatalogue::tabById(QStringLiteral("leaveby")).id,
             QStringLiteral("today"));
    QCOMPARE(DestinationCatalogue::tabById(QString()).id, QStringLiteral("today"));
}

void TstDestinationCatalogue::indexOfTabIsTheBarPosition()
{
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("today")), 0);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("ports")), 1);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("pack")), 2);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("memories")), 3);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("leaveby")), 0);
}

void TstDestinationCatalogue::hasTabIsFalseForAPageThatIsNotATab()
{
    QVERIFY(DestinationCatalogue::hasTab(QStringLiteral("today")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("leaveby")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("capture")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("screening")));
}

void TstDestinationCatalogue::everyRowIsNamedOnce()
{
    QSet<QString> seen;
    for (const DestinationRow &row : DestinationCatalogue::destinations()) {
        QVERIFY2(!seen.contains(row.id), qPrintable(row.id));
        seen.insert(row.id);
    }
    seen.clear();
    for (const TabRow &tab : DestinationCatalogue::tabs()) {
        QVERIFY2(!seen.contains(tab.id), qPrintable(tab.id));
        seen.insert(tab.id);
    }
}

void TstDestinationCatalogue::everyTabDeclaresAPage()
{
    for (const TabRow &tab : DestinationCatalogue::tabs()) {
        QVERIFY2(!tab.page.isEmpty(), qPrintable(tab.id));
        QVERIFY2(!tab.label.isEmpty(), qPrintable(tab.id));
        // A shipped tab paints its screen, so its stub line is empty. A stub
        // row would carry one, and the word budget counts it.
        QVERIFY2(tab.stubLine.isEmpty(), qPrintable(tab.id));
    }
}

QTEST_MAIN(TstDestinationCatalogue)
#include "tst_destination_catalogue.moc"
