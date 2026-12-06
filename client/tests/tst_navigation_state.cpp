// NavigationState: the one stack of overlays, the one open sheet, and what
// Back does with them. A sheet sits above the stack, so Back closes it first;
// an overlay opens once; closing the screening overlay forgets its day.

#include "TpNoModalDialogs.h"

#include <QtTest>

#include "ui/NavigationState.h"

class TstNavigationState : public QObject
{
    Q_OBJECT

private slots:
    void startsEmpty();
    void anOverlayOpensOnceAndAnEmptyIdOpensNothing();
    void theNamedOverlayFlagsFollowTheStack();
    void closingAnOverlayRemovesOnlyThatOne();
    void closingAnOverlayThatIsNotOpenChangesNothing();
    void closingScreeningForgetsItsDay();
    void aSheetAnnouncesOnlyWhenItChanges();
    void backClosesTheSheetBeforeTheStack();
    void backClosesTheTopOverlayAndStopsAtAnEmptyStack();
    void backOnTheScreeningOverlayForgetsItsDay();
    void presentingATabDropsTheFullScreenOverlays();
    void aScreeningDayAnnouncesOnlyWhenItChanges();
};

void TstNavigationState::startsEmpty()
{
    NavigationState nav(nullptr);
    QVERIFY(nav.stack().isEmpty());
    QVERIFY(nav.sheet().isEmpty());
    QVERIFY(nav.screeningDay().isEmpty());
    QVERIFY(nav.top().isEmpty());
}

void TstNavigationState::anOverlayOpensOnceAndAnEmptyIdOpensNothing()
{
    NavigationState nav(nullptr);
    QSignalSpy changed(&nav, &NavigationState::stackChanged);
    nav.openOverlay(QString());
    QCOMPARE(changed.count(), 0);
    nav.openOverlay(QStringLiteral("leaveby"));
    QCOMPARE(changed.count(), 1);
    nav.openOverlay(QStringLiteral("leaveby"));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(nav.stack(), QStringList{QStringLiteral("leaveby")});
    QCOMPARE(nav.top(), QStringLiteral("leaveby"));
}

void TstNavigationState::theNamedOverlayFlagsFollowTheStack()
{
    NavigationState nav(nullptr);
    QVERIFY(!nav.leaveByOpen() && !nav.captureOpen() && !nav.screeningOpen()
            && !nav.readinessOpen() && !nav.inTownOpen() && !nav.settingsOpen());
    nav.openOverlay(QStringLiteral("leaveby"));
    nav.openOverlay(QStringLiteral("capture"));
    nav.openOverlay(QStringLiteral("screening"));
    nav.openOverlay(QStringLiteral("readiness"));
    nav.openOverlay(QStringLiteral("intown"));
    nav.openOverlay(QStringLiteral("settings"));
    QVERIFY(nav.leaveByOpen() && nav.captureOpen() && nav.screeningOpen()
            && nav.readinessOpen() && nav.inTownOpen() && nav.settingsOpen());
    QVERIFY(nav.overlayOpen(QStringLiteral("settings")));
    QVERIFY(!nav.overlayOpen(QStringLiteral("nowhere")));
    QCOMPARE(nav.top(), QStringLiteral("settings"));
}

void TstNavigationState::closingAnOverlayRemovesOnlyThatOne()
{
    NavigationState nav(nullptr);
    nav.openOverlay(QStringLiteral("leaveby"));
    nav.openOverlay(QStringLiteral("capture"));
    nav.closeOverlay(QStringLiteral("leaveby"));
    QCOMPARE(nav.stack(), QStringList{QStringLiteral("capture")});
}

void TstNavigationState::closingAnOverlayThatIsNotOpenChangesNothing()
{
    NavigationState nav(nullptr);
    nav.openOverlay(QStringLiteral("leaveby"));
    QSignalSpy changed(&nav, &NavigationState::stackChanged);
    nav.closeOverlay(QStringLiteral("capture"));
    QCOMPARE(changed.count(), 0);
    QCOMPARE(nav.stack(), QStringList{QStringLiteral("leaveby")});
}

void TstNavigationState::closingScreeningForgetsItsDay()
{
    NavigationState nav(nullptr);
    nav.openOverlay(QStringLiteral("screening"));
    nav.setScreeningDay(QStringLiteral("2026-09-28"));
    QCOMPARE(nav.screeningDay(), QStringLiteral("2026-09-28"));
    nav.closeOverlay(QStringLiteral("screening"));
    QVERIFY(nav.screeningDay().isEmpty());
    QVERIFY(!nav.screeningOpen());
}

void TstNavigationState::aSheetAnnouncesOnlyWhenItChanges()
{
    NavigationState nav(nullptr);
    QSignalSpy changed(&nav, &NavigationState::sheetChanged);
    nav.setSheet(QStringLiteral("port-emergency"));
    QCOMPARE(nav.sheet(), QStringLiteral("port-emergency"));
    QCOMPARE(changed.count(), 1);
    nav.setSheet(QStringLiteral("port-emergency"));
    QCOMPARE(changed.count(), 1);
    nav.setSheet(QString());
    QCOMPARE(changed.count(), 2);
    QVERIFY(nav.sheet().isEmpty());
}

void TstNavigationState::backClosesTheSheetBeforeTheStack()
{
    NavigationState nav(nullptr);
    nav.openOverlay(QStringLiteral("leaveby"));
    nav.setSheet(QStringLiteral("port-emergency"));
    nav.back();
    QVERIFY(nav.sheet().isEmpty());
    QCOMPARE(nav.stack(), QStringList{QStringLiteral("leaveby")});
    nav.back();
    QVERIFY(nav.stack().isEmpty());
}

void TstNavigationState::backClosesTheTopOverlayAndStopsAtAnEmptyStack()
{
    NavigationState nav(nullptr);
    nav.openOverlay(QStringLiteral("leaveby"));
    nav.openOverlay(QStringLiteral("capture"));
    nav.back();
    QCOMPARE(nav.stack(), QStringList{QStringLiteral("leaveby")});
    nav.back();
    QVERIFY(nav.stack().isEmpty());

    QSignalSpy stack(&nav, &NavigationState::stackChanged);
    QSignalSpy sheet(&nav, &NavigationState::sheetChanged);
    nav.back(); // nothing open: nothing happens
    QCOMPARE(stack.count(), 0);
    QCOMPARE(sheet.count(), 0);
}

void TstNavigationState::backOnTheScreeningOverlayForgetsItsDay()
{
    NavigationState nav(nullptr);
    nav.openOverlay(QStringLiteral("screening"));
    nav.setScreeningDay(QStringLiteral("2026-09-29"));
    nav.back();
    QVERIFY(nav.stack().isEmpty());
    QVERIFY(nav.screeningDay().isEmpty());
}

void TstNavigationState::presentingATabDropsTheFullScreenOverlays()
{
    NavigationState nav(nullptr);
    for (const char *id : {"leaveby", "capture", "screening", "intown", "settings", "readiness"})
        nav.openOverlay(QString::fromLatin1(id));
    nav.setScreeningDay(QStringLiteral("2026-09-29"));
    nav.presentTab(QStringLiteral("today"));
    QCOMPARE(nav.tab(), QStringLiteral("today"));
    // Readiness is not one of the overlays a tab replaces.
    QCOMPARE(nav.stack(), QStringList{QStringLiteral("readiness")});
    QVERIFY(nav.screeningDay().isEmpty());

    QSignalSpy tab(&nav, &NavigationState::tabChanged);
    nav.setTab(QStringLiteral("today"));
    QCOMPARE(tab.count(), 0);
    nav.setTab(QStringLiteral("ports"));
    QCOMPARE(tab.count(), 1);
}

void TstNavigationState::aScreeningDayAnnouncesOnlyWhenItChanges()
{
    NavigationState nav(nullptr);
    QSignalSpy changed(&nav, &NavigationState::screeningDayChanged);
    nav.setScreeningDay(QStringLiteral("2026-09-28"));
    nav.setScreeningDay(QStringLiteral("2026-09-28"));
    QCOMPARE(changed.count(), 1);
}

QTEST_MAIN(TstNavigationState)
#include "tst_navigation_state.moc"