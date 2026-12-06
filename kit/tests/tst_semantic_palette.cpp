// TDD 01 6.4.10, step 3.11, gap S6. Colour resolution was split across three
// layers: the catalogue held raw tokens, two ViewModels turned a state into a
// QColor themselves, SkinController held a fourth map, and Theme.qml derived
// two alphas. This file is the one place a state word becomes a colour.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include <cmath>

#include "SemanticPalette.h"
#include "SkinCatalogue.h"

class TstSemanticPalette : public QObject
{
    Q_OBJECT

private slots:
    void everyDeclaredStateResolvesInEverySkin();
    void rawRolesReturnTheirOwnToken();
    void theLadderStatesAreTheStatusTokens();
    void theGroupDotIsWarnOnlyWhenBehind();
    void theDiaryMarksOneCriticalRow();
    void theDiaryRowNamesAndMeridiemsAreStatesToo();
    void theFrameStatesAnswerBothGrounds();
    void navInkResolvesSelectionAndGround();
    void theStatesQmlUsedToComposeAreRows();
    void theMemoriesLayoutStatesAreRows();
    void everyFrameInkReadsOnTheGroundItSitsOn();
    void derivedAlphasCarryTheirOwnAlpha();
    void anUnknownStateIsInk();
    void noTwoStatesAreNamedTwice();
};

void TstSemanticPalette::everyDeclaredStateResolvesInEverySkin()
{
    for (const SkinTokens &skin : SkinCatalogue::all()) {
        for (const QString &state : SemanticPalette::states()) {
            const QColor c = SemanticPalette::colorFor(skin, state);
            QVERIFY2(c.isValid(), qPrintable(skin.id + QLatin1Char('/') + state));
        }
    }
}

void TstSemanticPalette::rawRolesReturnTheirOwnToken()
{
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("programme"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("kraft")), skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("ink")), skin.ink);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navy")), skin.navy);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("penRed")), skin.penRed);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("grainDark")),
             skin.grainDark);
}

void TstSemanticPalette::theLadderStatesAreTheStatusTokens()
{
    // Brief 13 F1. LeaveByViewModel::borderState() returns these three words,
    // and the colour behind each one is decided here now, not there.
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("deck"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("ok")), skin.ok);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("warn")), skin.warn);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("alert")), skin.alert);
}

void TstSemanticPalette::theGroupDotIsWarnOnlyWhenBehind()
{
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("port"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("groupBehind")),
             skin.warn);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("groupWithParty")),
             skin.navy);
}

void TstSemanticPalette::theDiaryMarksOneCriticalRow()
{
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("night"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("diaryCritical")),
             skin.penRed);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("diaryOrdinary")),
             skin.navy);
}

void TstSemanticPalette::theDiaryRowNamesAndMeridiemsAreStatesToo()
{
    // Step 3.11 moved the clock colour here and left the name and the meridiem
    // deciding the same question in TodayViewModel, so the diary still had two
    // owners. Both are rows now.
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("night"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("diaryCriticalName")),
             skin.penRed);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("diaryOrdinaryName")),
             skin.ink);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("diaryCriticalMeridiem")),
             skin.penRed);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("diaryOrdinaryMeridiem")),
             skin.muted);
}

void TstSemanticPalette::theFrameStatesAnswerBothGrounds()
{
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("programme"));
    QCOMPARE(SemanticPalette::frameInk(skin, false), skin.navy);
    QCOMPARE(SemanticPalette::frameInk(skin, true), skin.card);
    QCOMPARE(SemanticPalette::frameGround(skin, false), skin.kraft);
    QCOMPARE(SemanticPalette::frameGround(skin, true), skin.navy);
    QCOMPARE(SemanticPalette::frameStatusInk(skin, false), skin.penRed);
    // Not penRed: it does not read on navy in any skin.
    QCOMPARE(SemanticPalette::frameStatusInk(skin, true), skin.card);
}

void TstSemanticPalette::navInkResolvesSelectionAndGround()
{
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("chartroom"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navSelected")),
             skin.penRed);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navUnselected")),
             skin.navy);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navSelectedDark")),
             skin.frame);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navUnselectedDark")),
             skin.card);
    // The same answer the state words give, through the pair the nav asks with.
    QCOMPARE(SemanticPalette::navInk(skin, true, false), skin.penRed);
    QCOMPARE(SemanticPalette::navInk(skin, false, false), skin.navy);
    QCOMPARE(SemanticPalette::navInk(skin, true, true), skin.frame);
    QCOMPARE(SemanticPalette::navInk(skin, false, true), skin.card);
}

void TstSemanticPalette::theStatesQmlUsedToComposeAreRows()
{
    // Defect D-8. Ten QML sites picked one of two RAW roles from a state with
    // a ternary - the same gap S6 split the C++ sweep already refused, wearing
    // a QML expression. The shell ground, the shell edge, the nav ground, the
    // nav edge, the camera chooser and the capture button are states now, so
    // the token behind each one is decided here.
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("programme"));

    // app-spec 4.2. On a phone the shell fills the screen, so the surround is
    // the page ground; on a desktop it is the letterbox behind the phone-shaped
    // frame, and the frame draws an edge only there.
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("shellSurround")),
             skin.navy);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("shellSurroundPhone")),
             skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("shellEdge")), skin.ink);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("shellEdgePhone")).alpha(),
             0);

    // The nav bar's ground and its edge, on the same two grounds its four inks
    // already answer for.
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navGround")), skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navGroundDark")),
             skin.navy);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navEdge")), skin.rule);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("navEdgeDark")), skin.ink);

    // The camera's mode and quality choosers, over the viewfinder.
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("cameraChoiceOn")),
             skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("cameraChoiceOff")),
             skin.rule);

    // Choice / tab selectors on cards (e.g. currency rail).
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("tabChoiceOn")),
             skin.ink);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("tabChoiceOff")),
             skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("tabChoiceOnText")),
             skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("tabChoiceOffText")),
             skin.ink);

    // The capture bar's buttons, at rest and held down.
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("captureButton")),
             skin.card);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("captureButtonDown")),
             skin.rule);

    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("shutterLive")), skin.navy);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("shutterRest")), skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("shutterLiveEdge")), skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("shutterRestEdge")), skin.navy);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("intownSelected")), skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("intownIdle")), skin.card);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("intownSelectedEdge")), skin.ink);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("intownIdleEdge")), skin.rule);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("intownRankedEdge")), skin.navy);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("intownTooFar")), skin.penRed);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("intownFit")), skin.muted);
}

void TstSemanticPalette::theMemoriesLayoutStatesAreRows()
{
    // memories-layout-1002. The Talk cell's live amber and the can's
    // vermilion are fixed colours - they name a state, not a skin - so they
    // are decided here like every other state, and the rest states route the
    // skin tokens the pills always wore.
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("programme"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("talkLive")),
             QColor::fromString("#e69f00"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("talkRest")), skin.navy);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("talkLiveText")),
             skin.ink);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("talkRestText")),
             skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("memoriesFilterOnText")),
             skin.kraft);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("memoriesFilterOffText")),
             skin.ink);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("binCanStroke")),
             QColor::fromString("#d73027"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("emergencyDialOn")),
             skin.penRed);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("emergencyDialOff")),
             skin.card);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("emergencyDialOnEdge")),
             skin.penRed);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("emergencyDialOffEdge")),
             skin.rule);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("emergencyDialOnText")),
             skin.frame);
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("emergencyDialOffText")),
             skin.ink);
}

namespace {

// WCAG 2.1 relative luminance and contrast ratio, the same arithmetic
// client/tools/contrast_check.py runs over the token pairs it knows about.
// That gate reads a hand-written list of pairs, so a component that paints a
// pair nobody added is unmeasured - which is how the frame shipped a status
// line at 1.00:1. This one asks the palette itself, so a frame state cannot
// be added without being measured.
double channel(double c)
{
    return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double luminance(const QColor &c)
{
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF())
        + 0.0722 * channel(c.blueF());
}

double contrast(const QColor &a, const QColor &b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

} // namespace

void TstSemanticPalette::everyFrameInkReadsOnTheGroundItSitsOn()
{
    // app-spec 2.5's floor for body text, on every skin and both grounds.
    // The frame is the one component drawn over every screen, so a pair that
    // fails here is unreadable everywhere at once.
    constexpr double kBodyFloor = 4.5;
    for (const SkinTokens &skin : SkinCatalogue::all()) {
        for (const bool dark : {false, true}) {
            const QColor ground = SemanticPalette::frameGround(skin, dark);
            const QColor ink = SemanticPalette::frameInk(skin, dark);
            const QColor status = SemanticPalette::frameStatusInk(skin, dark);
            const QString where =
                skin.id + (dark ? QStringLiteral("/dark") : QStringLiteral("/light"));
            QVERIFY2(contrast(ink, ground) >= kBodyFloor,
                     qPrintable(where + QStringLiteral(" ink ")
                                + QString::number(contrast(ink, ground), 'f', 2)));
            QVERIFY2(contrast(status, ground) >= kBodyFloor,
                     qPrintable(where + QStringLiteral(" status ")
                                + QString::number(contrast(status, ground), 'f', 2)));
        }
    }
}

void TstSemanticPalette::derivedAlphasCarryTheirOwnAlpha()
{
    // These two lived in Theme.qml, which is meant to hold geometry, motion
    // and nothing that resolves a colour.
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("programme"));
    const QColor rule = SemanticPalette::colorFor(skin, QStringLiteral("marginRule"));
    QCOMPARE(rule.redF(), skin.penRed.redF());
    QCOMPARE(rule.greenF(), skin.penRed.greenF());
    QCOMPARE(rule.blueF(), skin.penRed.blueF());
    QVERIFY(rule.alphaF() > 0.34 && rule.alphaF() < 0.36);

    const QColor scrim = SemanticPalette::colorFor(skin, QStringLiteral("scrim"));
    QCOMPARE(scrim.redF(), skin.ink.redF());
    QVERIFY(scrim.alphaF() > 0.41 && scrim.alphaF() < 0.43);
}

void TstSemanticPalette::anUnknownStateIsInk()
{
    // Ink, not transparent and not an invalid colour: an unnamed state must
    // still paint something a person can read, so the mistake is visible.
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("programme"));
    QCOMPARE(SemanticPalette::colorFor(skin, QStringLiteral("nope")), skin.ink);
    QCOMPARE(SemanticPalette::colorFor(skin, QString()), skin.ink);
}

void TstSemanticPalette::noTwoStatesAreNamedTwice()
{
    QSet<QString> seen;
    for (const QString &state : SemanticPalette::states()) {
        QVERIFY2(!seen.contains(state), qPrintable(state));
        seen.insert(state);
    }
}

QTEST_MAIN(TstSemanticPalette)
#include "tst_semantic_palette.moc"
