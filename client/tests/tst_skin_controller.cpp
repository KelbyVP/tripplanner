// SkinController persist, cycle, and token forwarding. Catalogue tables live
// in kit; bundled font load lives in app.
#include "TpNoModalDialogs.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <QFile>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QRegularExpression>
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
    void theStatesQmlUsedToComposeReachQml();
    void theQmlGateRefusesARawRoleInAConditionalBranch();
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

void TstSkinController::theStatesQmlUsedToComposeReachQml()
{
    // Defect D-8. Each of these was a QML ternary over two raw roles. They are
    // read as properties, not composed, and read through property() so the
    // Q_PROPERTY itself is what this pins - a plain getter would pass while
    // QML still could not see it.
    SkinController c(nullptr);
    c.setSkin(QStringLiteral("programme"));
    const SkinTokens t = SkinCatalogue::byId(QStringLiteral("programme"));

    const auto read = [&c](const char *name) {
        return c.property(name).value<QColor>();
    };
    QCOMPARE(read("shellSurround"), t.navy);
    QCOMPARE(read("shellSurroundPhone"), t.kraft);
    QCOMPARE(read("shellEdge"), t.ink);
    QCOMPARE(read("shellEdgePhone").alpha(), 0);
    QCOMPARE(read("navGround"), t.kraft);
    QCOMPARE(read("navGroundDark"), t.navy);
    QCOMPARE(read("navEdge"), t.rule);
    QCOMPARE(read("navEdgeDark"), t.ink);
    QCOMPARE(read("cameraChoiceOn"), t.kraft);
    QCOMPARE(read("cameraChoiceOff"), t.rule);
    QCOMPARE(read("captureButton"), t.card);
    QCOMPARE(read("captureButtonDown"), t.rule);
    QCOMPARE(read("shutterLive"), t.navy);
    QCOMPARE(read("shutterRest"), t.kraft);
    QCOMPARE(read("shutterLiveEdge"), t.kraft);
    QCOMPARE(read("shutterRestEdge"), t.navy);
    QCOMPARE(read("intownSelected"), t.kraft);
    QCOMPARE(read("intownIdle"), t.card);
    QCOMPARE(read("intownSelectedEdge"), t.ink);
    QCOMPARE(read("intownIdleEdge"), t.rule);
    QCOMPARE(read("intownRankedEdge"), t.navy);
    QCOMPARE(read("intownTooFar"), t.penRed);
    QCOMPARE(read("intownFit"), t.muted);
    QCOMPARE(read("emergencyDialOn"), t.penRed);
    QCOMPARE(read("emergencyDialOff"), t.card);
    QCOMPARE(read("emergencyDialOnEdge"), t.penRed);
    QCOMPARE(read("emergencyDialOffEdge"), t.rule);
    QCOMPARE(read("emergencyDialOnText"), t.frame);
    QCOMPARE(read("emergencyDialOffText"), t.ink);
}

void TstSkinController::theQmlGateRefusesARawRoleInAConditionalBranch()
{
    // Defect D-8. The QML colour sweep in tools/verify-ui.ps1 banned only
    // Qt.rgba / darker / lighter / tint, so a ternary picking one of two raw
    // roles from a state walked through it on ten live sites while the C++ half
    // of the same rule refused exactly that shape. The gate owns the sweep;
    // this pins the two things about it that can rot silently - the ban itself,
    // and that its role list is READ from kit/SkinCatalogue.h rather than
    // copied, so a sixteenth token joins the ban without an edit here.
    QFile gateFile(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/tools/gates/ui-static.ps1"));
    QVERIFY2(gateFile.open(QIODevice::ReadOnly), "tools/gates/ui-static.ps1 is missing");
    const QString gate = QString::fromUtf8(gateFile.readAll());

    QVERIFY2(gate.contains(QStringLiteral("PASS one-colour-owner qml-state")),
             "verify-ui.ps1 has no QML raw-role sweep");
    QVERIFY2(gate.contains(QStringLiteral("kit\\SkinCatalogue.h")),
             "the QML raw-role sweep does not read the roles from the catalogue");

    // Both patterns are lifted out of the script, so this test cannot hold a
    // second copy of the rule and drift away from the one that runs.
    const auto literal = [&gate](const QString &name) {
        const QRegularExpression assign(
            QStringLiteral("\\$%1\\s*=\\s*'([^']*)'").arg(name));
        const QRegularExpressionMatch m = assign.match(gate);
        return m.hasMatch() ? m.captured(1) : QString();
    };

    const QString memberPattern = literal(QStringLiteral("roleMemberPattern"));
    QVERIFY2(!memberPattern.isEmpty(), "the gate names no role-member pattern");
    QFile header(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/kit/SkinCatalogue.h"));
    QVERIFY(header.open(QIODevice::ReadOnly));
    const QString headerText = QString::fromUtf8(header.readAll());
    QStringList roles;
    const QRegularExpression member(memberPattern);
    QVERIFY2(member.isValid(), qPrintable(memberPattern));
    auto it = member.globalMatch(headerText);
    while (it.hasNext())
        roles << it.next().captured(1);
    // Every raw role SkinTokens declares, and nothing invented.
    QCOMPARE(roles.size(), 15);
    for (const char *role : {"kraft", "card", "ink", "navy", "rule", "alert"})
        QVERIFY2(roles.contains(QLatin1String(role)), role);

    const QString branchPattern = literal(QStringLiteral("stateBranchPattern"));
    QVERIFY2(!branchPattern.isEmpty(), "the gate names no conditional-branch pattern");
    const QRegularExpression branch(branchPattern);
    QVERIFY2(branch.isValid(), qPrintable(branchPattern));

    // The shape that shipped: two raw roles, and a role beside a literal.
    const QRegularExpressionMatch raw =
        branch.match(QStringLiteral("color: nav.dark ? Skin.navy : Skin.kraft"));
    QVERIFY(raw.hasMatch());
    QCOMPARE(raw.captured(QStringLiteral("a")), QStringLiteral("Skin.navy"));
    QCOMPARE(raw.captured(QStringLiteral("b")), QStringLiteral("Skin.kraft"));

    const QRegularExpressionMatch mixed = branch.match(
        QStringLiteral("border.color: frame.onPhone ? \"transparent\" : Skin.ink"));
    QVERIFY(mixed.hasMatch());
    QCOMPARE(mixed.captured(QStringLiteral("b")), QStringLiteral("Skin.ink"));

    // A ternary over two NAMED states is the shape the fix leaves behind, and
    // it must keep passing: the state-to-token map stays in one file either
    // way. So must a conditional that carries no colour at all.
    const QRegularExpressionMatch named = branch.match(
        QStringLiteral("color: nav.dark ? Skin.navGroundDark : Skin.navGround"));
    QVERIFY(named.hasMatch());
    for (const QString &captured : {named.captured(QStringLiteral("a")),
                                    named.captured(QStringLiteral("b"))}) {
        for (const QString &role : std::as_const(roles))
            QVERIFY2(captured != QStringLiteral("Skin.") + role, qPrintable(captured));
    }
    QVERIFY(!branch.match(QStringLiteral("border.width: frame.onPhone ? 0 : 1"))
                 .hasMatch());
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
