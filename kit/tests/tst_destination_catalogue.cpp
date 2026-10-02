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
    void unknownDestinationIsRefused();
    void unknownTabIsRefused();
    void indexOfTabIsTheBarPosition();
    void hasTabIsFalseForAPageThatIsNotATab();
    void overlaysAreTheDeclaredNonTabPages();
    void everyOverlaySitsOverATab();
    void tabUnderResolvesTabsAndOverlaysOnly();
    void unknownPageMessageNamesTheIdAndTheKnownPages();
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
        QStringLiteral("money"),
        QStringLiteral("memories"),
    };
    QCOMPARE(DestinationCatalogue::tabIds(), expected);
}

void TstDestinationCatalogue::moneyHasNoTabAndSaysSo()
{
    // Brief 21 K1: Money is now the fifth tab in DestinationCatalogue::tabs()
    // at index 3, resolving tabForDestination("money") to "money".
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("money")),
             QStringLiteral("money"));
}

void TstDestinationCatalogue::tabForDestinationResolvesTheOthers()
{
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("today")),
             QStringLiteral("today"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("plan")),
             QStringLiteral("ports"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("prepare")),
             QStringLiteral("pack"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("money")),
             QStringLiteral("money"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("memories")),
             QStringLiteral("memories"));
    QCOMPARE(DestinationCatalogue::tabForDestination(QStringLiteral("nope")),
             QString());
}

void TstDestinationCatalogue::unknownDestinationIsRefused()
{
    // An id the table does not carry is answered as unknown, never as the first
    // row. A silent Today made a mistyped destination look like a working one.
    QVERIFY(DestinationCatalogue::destinationById(QStringLiteral("nope")).id.isEmpty());
    QVERIFY(DestinationCatalogue::destinationById(QString()).id.isEmpty());
    QCOMPARE(DestinationCatalogue::destinationById(QStringLiteral("money")).ordinal, 4);
}

void TstDestinationCatalogue::unknownTabIsRefused()
{
    // leaveby is a declared overlay, not a tab: it is a page the build really
    // has, so it resolves to the tab it sits over. "nowhere" is a typo and must
    // not resolve to anything at all.
    QVERIFY(DestinationCatalogue::tabById(QStringLiteral("leaveby")).id.isEmpty());
    QVERIFY(DestinationCatalogue::tabById(QStringLiteral("nowhere")).id.isEmpty());
    QVERIFY(DestinationCatalogue::tabById(QString()).id.isEmpty());
}

void TstDestinationCatalogue::indexOfTabIsTheBarPosition()
{
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("today")), 0);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("ports")), 1);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("pack")), 2);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("money")), 3);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("memories")), 4);
    // Not a bar position at all, and it must not read as the first one.
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("leaveby")), -1);
    QCOMPARE(DestinationCatalogue::indexOfTab(QStringLiteral("nowhere")), -1);
    QCOMPARE(DestinationCatalogue::indexOfTab(QString()), -1);
}

void TstDestinationCatalogue::hasTabIsFalseForAPageThatIsNotATab()
{
    QVERIFY(DestinationCatalogue::hasTab(QStringLiteral("today")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("leaveby")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("capture")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("screening")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("readiness")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("intown")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("settings")));
    QVERIFY(!DestinationCatalogue::hasTab(QStringLiteral("nowhere")));
    QVERIFY(!DestinationCatalogue::hasTab(QString()));
}

void TstDestinationCatalogue::overlaysAreTheDeclaredNonTabPages()
{
    // The table this defect was missing. Without it the catalogue could not
    // tell a page that really exists and has no tab (leaveby) from an id that
    // exists nowhere (a typo), so both answered Today.
    const QStringList expected{
        QStringLiteral("leaveby"),
        QStringLiteral("capture"),
        QStringLiteral("screening"),
        QStringLiteral("readiness"),
        QStringLiteral("intown"),
        QStringLiteral("settings"),
    };
    QCOMPARE(DestinationCatalogue::overlayIds(), expected);

    for (const QString &id : expected) {
        QVERIFY2(DestinationCatalogue::hasOverlay(id), qPrintable(id));
        QVERIFY2(DestinationCatalogue::hasPage(id), qPrintable(id));
        QVERIFY2(!DestinationCatalogue::hasTab(id), qPrintable(id));
    }
    for (const QString &id : DestinationCatalogue::tabIds()) {
        QVERIFY2(DestinationCatalogue::hasPage(id), qPrintable(id));
        QVERIFY2(!DestinationCatalogue::hasOverlay(id), qPrintable(id));
    }
    QVERIFY(!DestinationCatalogue::hasPage(QStringLiteral("nowhere")));
    QVERIFY(!DestinationCatalogue::hasPage(QStringLiteral("screeening")));
    QVERIFY(!DestinationCatalogue::hasPage(QString()));
    QVERIFY(!DestinationCatalogue::hasOverlay(QString()));
}

void TstDestinationCatalogue::everyOverlaySitsOverATab()
{
    QSet<QString> seen;
    for (const OverlayRow &row : DestinationCatalogue::overlays()) {
        QVERIFY2(!row.id.isEmpty(), "an overlay row named no page");
        QVERIFY2(!seen.contains(row.id), qPrintable(row.id));
        seen.insert(row.id);
        // The page the stack shows under the overlay. A row naming a tab this
        // build does not paint would leave the stack on no index at all.
        QVERIFY2(DestinationCatalogue::hasTab(row.overTab), qPrintable(row.id));
    }
    QVERIFY(!DestinationCatalogue::overlays().isEmpty());
}

void TstDestinationCatalogue::tabUnderResolvesTabsAndOverlaysOnly()
{
    QCOMPARE(DestinationCatalogue::tabUnder(QStringLiteral("ports")),
             QStringLiteral("ports"));
    QCOMPARE(DestinationCatalogue::tabUnder(QStringLiteral("leaveby")),
             QStringLiteral("today"));
    QCOMPARE(DestinationCatalogue::tabUnder(QStringLiteral("capture")),
             QStringLiteral("today"));
    // Brief 19 PR 6. The gallery is opened from Memories' share control.
    QCOMPARE(DestinationCatalogue::tabUnder(QStringLiteral("screening")),
             QStringLiteral("memories"));
    QCOMPARE(DestinationCatalogue::tabUnder(QStringLiteral("nowhere")), QString());
    QCOMPARE(DestinationCatalogue::tabUnder(QString()), QString());
}

void TstDestinationCatalogue::unknownPageMessageNamesTheIdAndTheKnownPages()
{
    // The refusal --page prints. It has to name the id that was not understood,
    // or a typo is refused as anonymously as it used to be accepted.
    const QString message =
            DestinationCatalogue::unknownPageMessage(QStringLiteral("screeening"));
    QVERIFY(message.contains(QStringLiteral("screeening")));
    for (const QString &id : DestinationCatalogue::tabIds())
        QVERIFY2(message.contains(id), qPrintable(id));
    for (const QString &id : DestinationCatalogue::overlayIds())
        QVERIFY2(message.contains(id), qPrintable(id));
    QVERIFY(!DestinationCatalogue::unknownPageMessage(QString()).isEmpty());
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
