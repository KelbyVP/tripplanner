// TDD 01 step 3.7, gaps S20 / S21 / S31. app-spec 3.1 keys structure on window
// width in dp, in three classes; the client keyed it on the operating system, so
// an Android tablet got Compact and a 500 px Windows window did not. The
// breakpoint table lives here, pure, and every boundary is a case.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include <cmath>

#include "LayoutCatalogue.h"

class TstLayoutCatalogue : public QObject
{
    Q_OBJECT

private slots:
    void listsTheThreeAppSpecClasses();
    void rowsAscendByMinWidth();
    void compactHoldsBelowSixHundred();
    void mediumStartsAtExactlySixHundred();
    void expandedStartsAtExactlyTenForty();
    void aWidthOfZeroOrLessIsCompact();
    void paneCountsAreOneTwoThree();
    void compactAloneUsesTheBottomBar();
    void onlyExpandedCentresASheet();
    void marginIsSixteenOnCompactAndTwentyFourWide();
    void bySizeClassRoundTrips();
    void unknownSizeClassIsCompact();
    void textScaleClampsToTheTwoHundredPercentCeiling();
    void textScaleNeverFallsBelowOne();
    void textScaleRefusesANonNumber();
};

void TstLayoutCatalogue::listsTheThreeAppSpecClasses()
{
    const QStringList expected{
        QStringLiteral("compact"),
        QStringLiteral("medium"),
        QStringLiteral("expanded"),
    };
    QCOMPARE(LayoutCatalogue::sizeClasses(), expected);
    QCOMPARE(LayoutCatalogue::all().size(), 3);
}

void TstLayoutCatalogue::rowsAscendByMinWidth()
{
    int previous = -1;
    for (const LayoutProfile &row : LayoutCatalogue::all()) {
        QVERIFY2(row.minWidthDp > previous, qPrintable(row.sizeClass));
        previous = row.minWidthDp;
    }
    QCOMPARE(LayoutCatalogue::all().first().minWidthDp, 0);
}

void TstLayoutCatalogue::compactHoldsBelowSixHundred()
{
    QCOMPARE(LayoutCatalogue::forWidth(1).sizeClass, QStringLiteral("compact"));
    QCOMPARE(LayoutCatalogue::forWidth(400).sizeClass, QStringLiteral("compact"));
    QCOMPARE(LayoutCatalogue::forWidth(599.9).sizeClass, QStringLiteral("compact"));
}

void TstLayoutCatalogue::mediumStartsAtExactlySixHundred()
{
    QCOMPARE(LayoutCatalogue::forWidth(600).sizeClass, QStringLiteral("medium"));
    QCOMPARE(LayoutCatalogue::forWidth(1039).sizeClass, QStringLiteral("medium"));
    QCOMPARE(LayoutCatalogue::forWidth(1039.9).sizeClass, QStringLiteral("medium"));
}

void TstLayoutCatalogue::expandedStartsAtExactlyTenForty()
{
    QCOMPARE(LayoutCatalogue::forWidth(1040).sizeClass, QStringLiteral("expanded"));
    QCOMPARE(LayoutCatalogue::forWidth(3840).sizeClass, QStringLiteral("expanded"));
}

void TstLayoutCatalogue::aWidthOfZeroOrLessIsCompact()
{
    // A window reports 0 before it is shown, and a negative width is a caller
    // fault. Both resolve rather than leaving the shell with no profile.
    QCOMPARE(LayoutCatalogue::forWidth(0).sizeClass, QStringLiteral("compact"));
    QCOMPARE(LayoutCatalogue::forWidth(-1).sizeClass, QStringLiteral("compact"));
    // A width that is not a number compares false against every breakpoint, so
    // without its own guard it would fall through the loop and answer with
    // whatever the first row happened to be. It is guarded, and this is it.
    QCOMPARE(LayoutCatalogue::forWidth(std::nan("")).sizeClass,
             QStringLiteral("compact"));
}

void TstLayoutCatalogue::paneCountsAreOneTwoThree()
{
    QCOMPARE(LayoutCatalogue::forWidth(400).paneCount, 1);
    QCOMPARE(LayoutCatalogue::forWidth(800).paneCount, 2);
    QCOMPARE(LayoutCatalogue::forWidth(1600).paneCount, 3);
}

void TstLayoutCatalogue::compactAloneUsesTheBottomBar()
{
    QCOMPARE(LayoutCatalogue::forWidth(400).navStyle, QStringLiteral("bottom"));
    QCOMPARE(LayoutCatalogue::forWidth(800).navStyle, QStringLiteral("rail"));
    QCOMPARE(LayoutCatalogue::forWidth(1600).navStyle, QStringLiteral("rail"));
}

void TstLayoutCatalogue::onlyExpandedCentresASheet()
{
    // app-spec 2.5 and 3.1: a sheet rises from the bottom edge until the layout
    // is wide enough to centre it as a dialog.
    QCOMPARE(LayoutCatalogue::forWidth(400).sheetStyle, QStringLiteral("bottom"));
    QCOMPARE(LayoutCatalogue::forWidth(800).sheetStyle, QStringLiteral("bottom"));
    QCOMPARE(LayoutCatalogue::forWidth(1600).sheetStyle, QStringLiteral("dialog"));
}

void TstLayoutCatalogue::marginIsSixteenOnCompactAndTwentyFourWide()
{
    QCOMPARE(LayoutCatalogue::forWidth(400).screenMarginDp, 16);
    QCOMPARE(LayoutCatalogue::forWidth(800).screenMarginDp, 24);
    QCOMPARE(LayoutCatalogue::forWidth(1600).screenMarginDp, 24);
}

void TstLayoutCatalogue::bySizeClassRoundTrips()
{
    for (const LayoutProfile &row : LayoutCatalogue::all()) {
        const LayoutProfile back = LayoutCatalogue::bySizeClass(row.sizeClass);
        QCOMPARE(back.sizeClass, row.sizeClass);
        QCOMPARE(back.paneCount, row.paneCount);
        QCOMPARE(back.screenMarginDp, row.screenMarginDp);
    }
}

void TstLayoutCatalogue::unknownSizeClassIsCompact()
{
    QCOMPARE(LayoutCatalogue::bySizeClass(QStringLiteral("huge")).sizeClass,
             QStringLiteral("compact"));
    QCOMPARE(LayoutCatalogue::bySizeClass(QString()).sizeClass,
             QStringLiteral("compact"));
}

void TstLayoutCatalogue::textScaleClampsToTheTwoHundredPercentCeiling()
{
    // app-spec 2.3: type scales to 200% without a clipped screen. Past that the
    // gate has no measured layout, so the ceiling is the answer.
    QCOMPARE(LayoutCatalogue::clampTextScale(1.0), 1.0);
    QCOMPARE(LayoutCatalogue::clampTextScale(1.5), 1.5);
    QCOMPARE(LayoutCatalogue::clampTextScale(2.0), 2.0);
    QCOMPARE(LayoutCatalogue::clampTextScale(3.5), 2.0);
}

void TstLayoutCatalogue::textScaleNeverFallsBelowOne()
{
    // Shrinking type is not a setting this app offers: app-spec 2.3 says body
    // text is never smaller for content.
    QCOMPARE(LayoutCatalogue::clampTextScale(0.5), 1.0);
    QCOMPARE(LayoutCatalogue::clampTextScale(0.0), 1.0);
    QCOMPARE(LayoutCatalogue::clampTextScale(-2.0), 1.0);
}

void TstLayoutCatalogue::textScaleRefusesANonNumber()
{
    QCOMPARE(LayoutCatalogue::clampTextScale(std::nan("")), 1.0);
    QCOMPARE(LayoutCatalogue::clampTextScale(
                 std::numeric_limits<qreal>::infinity()),
             2.0);
}

QTEST_MAIN(TstLayoutCatalogue)
#include "tst_layout_catalogue.moc"
