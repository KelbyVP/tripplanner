// TDD 01 6.4.4, step 3.7, gaps S20 / S21 / S31. The QML singleton `Layout`.
// One input - the viewport - and every structural answer falls out of the
// breakpoint table. dp() and sp() are the two units app-spec 2.3 and 2.4 ask
// for and the client never had.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include <limits>

#include "LayoutService.h"

class TstLayoutService : public QObject
{
    Q_OBJECT

private slots:
    void aFreshServiceIsCompact();
    void theViewportDrivesEveryStructuralAnswer();
    void theSameViewportTwiceEmitsOnce();
    void classBooleansAgreeWithTheSizeClass();
    void dpMultipliesByDensity();
    void densityRefusesZeroOrLess();
    void spAppliesTextScaleOnTopOfDp();
    void textScaleIsClampedByTheCatalogue();
    void theSameTextScaleTwiceEmitsOnce();
    void sizeClassForAsksWithoutChangingState();
    void screenMarginIsSixteenCompactTwentyFourWide();
};

void TstLayoutService::aFreshServiceIsCompact()
{
    // Before the shell has a size, the narrowest layout is the safe answer.
    LayoutService layout(nullptr);
    QCOMPARE(layout.sizeClass(), QStringLiteral("compact"));
    QCOMPARE(layout.widthDp(), 0.0);
    QCOMPARE(layout.heightDp(), 0.0);
    QCOMPARE(layout.textScale(), 1.0);
    QCOMPARE(layout.density(), 1.0);
}

void TstLayoutService::theViewportDrivesEveryStructuralAnswer()
{
    LayoutService layout(nullptr);
    layout.setViewport(400, 900);
    QCOMPARE(layout.sizeClass(), QStringLiteral("compact"));
    QCOMPARE(layout.paneCount(), 1);
    QCOMPARE(layout.navStyle(), QStringLiteral("bottom"));
    QCOMPARE(layout.sheetStyle(), QStringLiteral("bottom"));

    layout.setViewport(800, 600);
    QCOMPARE(layout.sizeClass(), QStringLiteral("medium"));
    QCOMPARE(layout.paneCount(), 2);
    QCOMPARE(layout.navStyle(), QStringLiteral("rail"));

    layout.setViewport(1600, 1000);
    QCOMPARE(layout.sizeClass(), QStringLiteral("expanded"));
    QCOMPARE(layout.paneCount(), 3);
    QCOMPARE(layout.sheetStyle(), QStringLiteral("dialog"));
    QCOMPARE(layout.widthDp(), 1600.0);
    QCOMPARE(layout.heightDp(), 1000.0);
}

void TstLayoutService::theSameViewportTwiceEmitsOnce()
{
    // A window emits width and height changes separately, so the shell calls
    // this on every frame of a drag. A repaint per identical call would rebind
    // every screen.
    LayoutService layout(nullptr);
    QSignalSpy spy(&layout, &LayoutService::viewportChanged);
    layout.setViewport(400, 900);
    QCOMPARE(spy.count(), 1);
    layout.setViewport(400, 900);
    QCOMPARE(spy.count(), 1);
    layout.setViewport(401, 900);
    QCOMPARE(spy.count(), 2);
}

void TstLayoutService::classBooleansAgreeWithTheSizeClass()
{
    LayoutService layout(nullptr);
    layout.setViewport(400, 900);
    QVERIFY(layout.compact());
    QVERIFY(!layout.medium());
    QVERIFY(!layout.expanded());
    layout.setViewport(800, 900);
    QVERIFY(!layout.compact());
    QVERIFY(layout.medium());
    QVERIFY(!layout.expanded());
    layout.setViewport(1600, 900);
    QVERIFY(!layout.compact());
    QVERIFY(!layout.medium());
    QVERIFY(layout.expanded());
}

void TstLayoutService::dpMultipliesByDensity()
{
    LayoutService layout(nullptr);
    QCOMPARE(layout.dp(16), 16.0);
    layout.setDensity(2.0);
    QCOMPARE(layout.dp(16), 32.0);
    QCOMPARE(layout.dp(0), 0.0);
}

void TstLayoutService::densityRefusesZeroOrLess()
{
    // A zero density collapses every measurement on the screen to nothing, so
    // an unusable value keeps the last good one rather than being applied.
    LayoutService layout(nullptr);
    layout.setDensity(2.0);
    layout.setDensity(0.0);
    QCOMPARE(layout.density(), 2.0);
    layout.setDensity(-1.0);
    QCOMPARE(layout.density(), 2.0);
    // A comparison against NaN is false in both directions, so `density <= 0`
    // waves it through and every dp() and sp() on the screen answers NaN from
    // then on. clampTextScale and forWidth both name NaN; this guard did not.
    layout.setDensity(std::numeric_limits<qreal>::quiet_NaN());
    QCOMPARE(layout.density(), 2.0);
    QCOMPARE(layout.dp(16), 32.0);
}

void TstLayoutService::spAppliesTextScaleOnTopOfDp()
{
    LayoutService layout(nullptr);
    layout.setTextScale(2.0);
    QCOMPARE(layout.sp(16), 32.0);
    layout.setDensity(1.5);
    QCOMPARE(layout.sp(16), 48.0);
}

void TstLayoutService::textScaleIsClampedByTheCatalogue()
{
    LayoutService layout(nullptr);
    layout.setTextScale(3.0);
    QCOMPARE(layout.textScale(), 2.0);
    layout.setTextScale(0.25);
    QCOMPARE(layout.textScale(), 1.0);
}

void TstLayoutService::theSameTextScaleTwiceEmitsOnce()
{
    LayoutService layout(nullptr);
    QSignalSpy spy(&layout, &LayoutService::textScaleChanged);
    layout.setTextScale(1.5);
    QCOMPARE(spy.count(), 1);
    layout.setTextScale(1.5);
    QCOMPARE(spy.count(), 1);
    // Clamped values collapse too: 3.0 and 4.0 are both 2.0.
    layout.setTextScale(3.0);
    QCOMPARE(spy.count(), 2);
    layout.setTextScale(4.0);
    QCOMPARE(spy.count(), 2);
}

void TstLayoutService::sizeClassForAsksWithoutChangingState()
{
    // The shell asks what a candidate width would be before it commits to one.
    LayoutService layout(nullptr);
    layout.setViewport(400, 900);
    QCOMPARE(layout.sizeClassFor(1600), QStringLiteral("expanded"));
    QCOMPARE(layout.sizeClass(), QStringLiteral("compact"));
}

void TstLayoutService::screenMarginIsSixteenCompactTwentyFourWide()
{
    LayoutService layout(nullptr);
    layout.setViewport(400, 900);
    QCOMPARE(layout.screenMarginDp(), 16);
    layout.setDensity(2.0);
    QCOMPARE(layout.screenMargin(), 32.0);
    layout.setViewport(1600, 900);
    QCOMPARE(layout.screenMarginDp(), 24);
    QCOMPARE(layout.screenMargin(), 48.0);
}

QTEST_MAIN(TstLayoutService)
#include "tst_layout_service.moc"
