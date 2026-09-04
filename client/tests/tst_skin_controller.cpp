// SkinController persist, cycle, and token forwarding. Catalogue tables live
// in kit; bundled font load lives in app.
#include "TpNoModalDialogs.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QSettings>
#include <QSignalSpy>

#include "SkinCatalogue.h"
#include "SkinController.h"

class TstSkinController : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void startsOnProgramme();
    void setSkinChangesTokens();
    void cycleVisitsEveryIdAndWraps();
    void cycleEmitsSkinChanged();
    void readsEveryProperty();
    void restoreReadsTheSavedSkin();
    void restoreIgnoresAnUnknownSavedSkin();
    void lookLockOverridesTheSavedSkin();
    void applySameIdIsNoOp();
    void lookLockCycleDoesNotPersist();
    void tabInkFollowsSelectedAndDark();
    void everyColourReachesQmlAsANotifyingProperty();
    void tokensMatchTheCatalogue();
    void fontSansIsInter();
    void fontScriptIsDancingScript();
};

void TstSkinController::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("SkinControllerTest"));
}

void TstSkinController::init()
{
    QSettings().clear();
    SkinController::setLookLock(false);
}

void TstSkinController::startsOnProgramme()
{
    SkinController c(nullptr);
    QCOMPARE(c.skinId(), QStringLiteral("programme"));
}

void TstSkinController::setSkinChangesTokens()
{
    SkinController c(nullptr);
    c.setSkin(QStringLiteral("night"));
    QCOMPARE(c.skinId(), QStringLiteral("night"));
    QCOMPARE(c.kraft(), SkinCatalogue::byId(QStringLiteral("night")).kraft);
}

void TstSkinController::cycleVisitsEveryIdAndWraps()
{
    SkinController c(nullptr);
    const QStringList ids = SkinCatalogue::ids();
    QStringList seen{c.skinId()};

    for (int i = 1; i < ids.size(); ++i) {
        c.cycle();
        seen.push_back(c.skinId());
    }
    QCOMPARE(seen, ids);

    c.cycle();
    QCOMPARE(c.skinId(), ids.first());
}

void TstSkinController::cycleEmitsSkinChanged()
{
    SkinController c(nullptr);
    QSignalSpy spy(&c, &SkinController::skinChanged);
    c.cycle();
    QCOMPARE(spy.count(), 1);
}

void TstSkinController::readsEveryProperty()
{
    SkinController c(nullptr);
    tpSweepProperties(&c);
}

void TstSkinController::restoreReadsTheSavedSkin()
{
    {
        SkinController writer(nullptr);
        writer.setSkin(QStringLiteral("deck"));
    }
    SkinController reader(nullptr);
    QCOMPARE(reader.skinId(), QStringLiteral("deck"));
}

void TstSkinController::restoreIgnoresAnUnknownSavedSkin()
{
    QSettings().setValue(QStringLiteral("skin/id"), QStringLiteral("mildew"));
    SkinController c(nullptr);
    QCOMPARE(c.skinId(), QStringLiteral("programme"));
}

void TstSkinController::lookLockOverridesTheSavedSkin()
{
    QCOMPARE(SkinController::lookLock(), false);
    QSettings().setValue(QStringLiteral("skin/id"), QStringLiteral("night"));
    SkinController::setLookLock(true);
    QCOMPARE(SkinController::lookLock(), true);
    SkinController c(nullptr);
    QCOMPARE(c.skinId(), QStringLiteral("programme"));
}

void TstSkinController::applySameIdIsNoOp()
{
    SkinController c(nullptr);
    QSignalSpy spy(&c, &SkinController::skinChanged);
    c.setSkin(QStringLiteral("programme"));
    QCOMPARE(spy.count(), 0);
}

void TstSkinController::lookLockCycleDoesNotPersist()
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

void TstSkinController::tabInkFollowsSelectedAndDark()
{
    SkinController c(nullptr);
    QCOMPARE(c.tabInk(true, false), c.penRed());
    QCOMPARE(c.tabInk(false, false), c.navy());
    QCOMPARE(c.tabInk(true, true), c.frame());
    QCOMPARE(c.tabInk(false, true), c.card());
}

// The nav bar bound `Skin.tabInk(selected, dark)`. A QML binding records the
// notifying properties it read while evaluating, and a method call records
// none, so the bar painted once and then kept the previous skin's ink after
// Ctrl+T while its ground repainted. The four inks are properties now, and no
// colour on this class may be invokable again.
void TstSkinController::everyColourReachesQmlAsANotifyingProperty()
{
    SkinController c(nullptr);
    QCOMPARE(c.navSelected(), c.tabInk(true, false));
    QCOMPARE(c.navUnselected(), c.tabInk(false, false));
    QCOMPARE(c.navSelectedDark(), c.tabInk(true, true));
    QCOMPARE(c.navUnselectedDark(), c.tabInk(false, true));

    const QMetaObject *meta = c.metaObject();
    for (const char *name : {"navSelected", "navUnselected", "navSelectedDark",
                             "navUnselectedDark"}) {
        const int index = meta->indexOfProperty(name);
        QVERIFY2(index >= 0, name);
        QVERIFY2(meta->property(index).hasNotifySignal(), name);
    }
    for (int i = 0; i < meta->methodCount(); ++i) {
        const QMetaMethod method = meta->method(i);
        if (method.methodType() != QMetaMethod::Method)
            continue;
        QVERIFY2(method.returnMetaType().id() != QMetaType::QColor,
                 method.methodSignature().constData());
    }
}

void TstSkinController::tokensMatchTheCatalogue()
{
    SkinController c(nullptr);
    c.setSkin(QStringLiteral("night"));
    QCOMPARE(c.tokens().id, QStringLiteral("night"));
    QCOMPARE(c.tokens().ink, SkinCatalogue::byId(QStringLiteral("night")).ink);
}

void TstSkinController::fontSansIsInter()
{
    SkinController c(nullptr);
    QCOMPARE(c.fontSans(), QStringLiteral("Inter"));
}

void TstSkinController::fontScriptIsDancingScript()
{
    SkinController c(nullptr);
    QCOMPARE(c.fontScript(), QStringLiteral("Dancing Script"));
}

QTEST_MAIN(TstSkinController)
#include "tst_skin_controller.moc"
