// SkinCatalogue + SkinController: the skin token seam (app-spec 2.7).
#include "TpNoModalDialogs.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <QFontDatabase>
#include <QQmlEngine>
#include <QSettings>

#include "Fonts.h"
#include "SkinCatalogue.h"
#include "SkinController.h"

class TstSkinCatalogue : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    // Expected: the five normative skins, in order, each fully populated.
    void listsFiveSkins();
    void everyTokenIsSet();
    void stackedFillsAreDistinct();
    void tableIsBuiltOnce();

    // Edge and error: an unknown or empty id falls back to the first skin.
    void unknownIdFallsBackToFirst();
    void emptyIdFallsBackToFirst();

    // Controller: default skin, explicit set, and a full cycle that wraps.
    void startsOnProgramme();
    void setSkinChangesTokens();
    void cycleVisitsEveryIdAndWraps();
    void cycleEmitsSkinChanged();
    void readsEveryProperty();

    // Persistence: what persist() writes, restore() reads back.
    void restoreReadsTheSavedSkin();
    void restoreIgnoresAnUnknownSavedSkin();
    void lookLockOverridesTheSavedSkin();
    void applySameIdIsNoOp();
    void lookLockCycleDoesNotPersist();
    void tabInkFollowsSelectedAndDark();
    void tokensMatchTheCatalogue();
    void bundledFontsLoad();
    void missingFontPathIsReported();

    // Programme carries the journal hexes. The old brochure cream (#fff8f0)
    // is not a live token.
    void programmeUsesJournalHexes();

    // The leave-by card needs three distinct fills.
    void ladderFillsAreDistinct();

    // fontSans names the bundled Inter family. Segoe UI is not on Android/iOS,
    // so a Windows-only family would leave the registered Inter unused.
    void fontSansIsInter();
    void fontScriptIsDancingScript();
};

void TstSkinCatalogue::initTestCase()
{
    // Never write to the real device settings from a test run.
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("SkinCatalogueTest"));
}

void TstSkinCatalogue::init()
{
    QSettings().clear();
    SkinController::setLookLock(false);
}

void TstSkinCatalogue::listsFiveSkins()
{
    const QStringList expected{
        QStringLiteral("programme"),
        QStringLiteral("port"),
        QStringLiteral("deck"),
        QStringLiteral("night"),
        QStringLiteral("plain"),
    };
    QCOMPARE(SkinCatalogue::ids(), expected);
    QCOMPARE(SkinCatalogue::all().size(), 5);
}

void TstSkinCatalogue::everyTokenIsSet()
{
    for (const auto &s : SkinCatalogue::all()) {
        QVERIFY2(!s.name.isEmpty(), qPrintable(s.id));
        QVERIFY2(!s.id.isEmpty(), qPrintable(s.id));
        QVERIFY2(s.kraft.isValid(), qPrintable(s.id));
        QVERIFY2(s.card.isValid(), qPrintable(s.id));
        QVERIFY2(s.frame.isValid(), qPrintable(s.id));
        QVERIFY2(s.ink.isValid(), qPrintable(s.id));
        QVERIFY2(s.muted.isValid(), qPrintable(s.id));
        QVERIFY2(s.penRed.isValid(), qPrintable(s.id));
        QVERIFY2(s.stampFill.isValid(), qPrintable(s.id));
        QVERIFY2(s.navy.isValid(), qPrintable(s.id));
        QVERIFY2(s.rule.isValid(), qPrintable(s.id));
        QVERIFY2(s.tape.isValid(), qPrintable(s.id));
        QVERIFY2(s.grainLight.isValid(), qPrintable(s.id));
        QVERIFY2(s.grainDark.isValid(), qPrintable(s.id));
        QVERIFY2(s.ok.isValid(), qPrintable(s.id));
        QVERIFY2(s.warn.isValid(), qPrintable(s.id));
        QVERIFY2(s.alert.isValid(), qPrintable(s.id));
    }
}

void TstSkinCatalogue::stackedFillsAreDistinct()
{
    for (const auto &s : SkinCatalogue::all()) {
        QVERIFY2(s.ink != s.navy, qPrintable(s.id + QStringLiteral(" ink==navy")));
        QVERIFY2(s.rule != s.ink, qPrintable(s.id + QStringLiteral(" rule==ink")));
    }
}

void TstSkinCatalogue::tableIsBuiltOnce()
{
    // The table is normative and constant, so every caller shares one copy.
    QCOMPARE(&SkinCatalogue::all(), &SkinCatalogue::all());
}

void TstSkinCatalogue::unknownIdFallsBackToFirst()
{
    QCOMPARE(SkinCatalogue::byId(QStringLiteral("no-such-skin")).id,
             SkinCatalogue::all().first().id);
}

void TstSkinCatalogue::emptyIdFallsBackToFirst()
{
    QCOMPARE(SkinCatalogue::byId(QString()).id, SkinCatalogue::all().first().id);
}

void TstSkinCatalogue::startsOnProgramme()
{
    SkinController c(nullptr);
    QCOMPARE(c.skinId(), QStringLiteral("programme"));
}

void TstSkinCatalogue::setSkinChangesTokens()
{
    SkinController c(nullptr);
    c.setSkin(QStringLiteral("night"));
    QCOMPARE(c.skinId(), QStringLiteral("night"));
    QCOMPARE(c.kraft(), SkinCatalogue::byId(QStringLiteral("night")).kraft);
}

void TstSkinCatalogue::cycleVisitsEveryIdAndWraps()
{
    SkinController c(nullptr);
    const QStringList ids = SkinCatalogue::ids();
    QStringList seen{c.skinId()};

    for (int i = 1; i < ids.size(); ++i) {
        c.cycle();
        seen.push_back(c.skinId());
    }
    QCOMPARE(seen, ids);

    // One more cycle wraps to the start.
    c.cycle();
    QCOMPARE(c.skinId(), ids.first());
}

void TstSkinCatalogue::cycleEmitsSkinChanged()
{
    SkinController c(nullptr);
    QSignalSpy spy(&c, &SkinController::skinChanged);
    c.cycle();
    QCOMPARE(spy.count(), 1);
}

void TstSkinCatalogue::readsEveryProperty()
{
    SkinController c(nullptr);
    tpSweepProperties(&c);
}

void TstSkinCatalogue::restoreReadsTheSavedSkin()
{
    {
        SkinController writer(nullptr);
        writer.setSkin(QStringLiteral("deck"));
    }
    SkinController reader(nullptr);
    QCOMPARE(reader.skinId(), QStringLiteral("deck"));
}

void TstSkinCatalogue::restoreIgnoresAnUnknownSavedSkin()
{
    // Error case: a stored id from an older build must not blank the screen.
    QSettings().setValue(QStringLiteral("skin/id"), QStringLiteral("mildew"));
    SkinController c(nullptr);
    QCOMPARE(c.skinId(), QStringLiteral("programme"));
}

void TstSkinCatalogue::lookLockOverridesTheSavedSkin()
{
    QCOMPARE(SkinController::lookLock(), false);
    QSettings().setValue(QStringLiteral("skin/id"), QStringLiteral("night"));
    SkinController::setLookLock(true);
    QCOMPARE(SkinController::lookLock(), true);
    SkinController c(nullptr);
    QCOMPARE(c.skinId(), QStringLiteral("programme"));
}

void TstSkinCatalogue::programmeUsesJournalHexes()
{
    const SkinTokens programme = SkinCatalogue::byId(QStringLiteral("programme"));
    QCOMPARE(programme.kraft, QColor::fromString("#e8dcc6"));
    QCOMPARE(programme.card, QColor::fromString("#f2e9d6"));
    QCOMPARE(programme.ink, QColor::fromString("#2b2a26"));
    QCOMPARE(programme.penRed, QColor::fromString("#a3301e"));
    QCOMPARE(programme.navy, QColor::fromString("#1f3a5f"));
    QCOMPARE(programme.ok, QColor::fromString("#2f6b4f"));
    QCOMPARE(programme.frame, QColor::fromString("#fbf7ec"));
    QCOMPARE(programme.warn, QColor::fromString("#8a4b00"));
    QCOMPARE(programme.alert, QColor::fromString("#b3402f"));
}

void TstSkinCatalogue::applySameIdIsNoOp()
{
    SkinController c(nullptr);
    QSignalSpy spy(&c, &SkinController::skinChanged);
    c.setSkin(QStringLiteral("programme"));
    QCOMPARE(spy.count(), 0);
}

void TstSkinCatalogue::lookLockCycleDoesNotPersist()
{
    {
        SkinController writer(nullptr);
        writer.setSkin(QStringLiteral("deck"));
    }
    SkinController::setLookLock(true);
    SkinController locker(nullptr);
    QCOMPARE(locker.skinId(), QStringLiteral("programme"));
    locker.cycle();
    SkinController::setLookLock(false);
    SkinController reader(nullptr);
    QCOMPARE(reader.skinId(), QStringLiteral("deck"));
}

void TstSkinCatalogue::tabInkFollowsSelectedAndDark()
{
    SkinController c(nullptr);
    QCOMPARE(c.tabInk(true, false), c.penRed());
    QCOMPARE(c.tabInk(false, false), c.navy());
    QCOMPARE(c.tabInk(true, true), c.frame());
    QCOMPARE(c.tabInk(false, true), c.card());
}

void TstSkinCatalogue::tokensMatchTheCatalogue()
{
    SkinController c(nullptr);
    c.setSkin(QStringLiteral("night"));
    QCOMPARE(c.tokens().id, QStringLiteral("night"));
    QCOMPARE(c.tokens().ink, SkinCatalogue::byId(QStringLiteral("night")).ink);
}

void TstSkinCatalogue::bundledFontsLoad()
{
    QVERIFY(loadBundledFonts());
    QVERIFY(journalFamiliesPresent());
    QVERIFY(QFontDatabase::families().contains(QLatin1String("Dancing Script")));
}

void TstSkinCatalogue::missingFontPathIsReported()
{
    QStringList failed;
    QVERIFY(!loadFonts({QStringLiteral("sadf1sakj:/nope.ttf")}, &failed));
    QCOMPARE(failed.size(), 1);
}

void TstSkinCatalogue::ladderFillsAreDistinct()
{
    for (const auto &s : SkinCatalogue::all()) {
        QVERIFY2(s.ok != s.warn, qPrintable(s.id));
        QVERIFY2(s.warn != s.alert, qPrintable(s.id));
        QVERIFY2(s.ok != s.alert, qPrintable(s.id));
    }
}

void TstSkinCatalogue::fontSansIsInter()
{
    SkinController c(nullptr);
    QCOMPARE(c.fontSans(), QStringLiteral("Inter"));
}

void TstSkinCatalogue::fontScriptIsDancingScript()
{
    SkinController c(nullptr);
    QCOMPARE(c.fontScript(), QStringLiteral("Dancing Script"));
}

QTEST_MAIN(TstSkinCatalogue)
#include "tst_skin_catalogue.moc"
