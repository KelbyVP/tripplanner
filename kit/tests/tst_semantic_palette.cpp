// TDD 01 6.4.10, step 3.11, gap S6. Colour resolution was split across three
// layers: the catalogue held raw tokens, two ViewModels turned a state into a
// QColor themselves, SkinController held a fourth map, and Theme.qml derived
// two alphas. This file is the one place a state word becomes a colour.
#include "TpNoModalDialogs.h"

#include <QtTest>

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
    void navInkResolvesSelectionAndGround();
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

void TstSemanticPalette::navInkResolvesSelectionAndGround()
{
    const SkinTokens skin = SkinCatalogue::byId(QStringLiteral("plain"));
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
