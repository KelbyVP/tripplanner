// TDD 01 6.4.5, step 3.9, gap S29. The QML singleton `Actions`. It projects the
// kit table against this device's keyboard capability and is the one object
// that decides an action may fire.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "ActionCatalogue.h"
#include "ActionRegistry.h"
#include "platform/PlatformCapabilities.h"

class TstActionRegistry : public QObject
{
    Q_OBJECT

private slots:
    void actionsProjectEveryColumnQmlReads();
    void enabledActionsAreEmptyWithoutAKeyboard();
    void enabledActionsAppearWhenAKeyboardDoes();
    void aCapabilityChangeRepaintsTheList();
    void triggerEmitsTheActivatedId();
    void triggerRefusesADisabledAction();
    void triggerRefusesAnUnknownAction();
    void destinationForResolvesTheTabToOpen();
};

namespace {

/// A capability set this test owns, so nothing depends on the machine it runs
/// on and neither case can be reached only on one platform.
PlatformCapabilities *withKeyboard(bool hasKeyboard, QObject *parent)
{
    auto *caps = new PlatformCapabilities(parent);
    caps->setHasKeyboardForTest(hasKeyboard);
    return caps;
}

} // namespace

void TstActionRegistry::actionsProjectEveryColumnQmlReads()
{
    QObject owner;
    ActionRegistry registry(withKeyboard(true, &owner), nullptr);
    const QVariantList rows = registry.actions();
    QCOMPARE(rows.size(), ActionCatalogue::all().size());
    const QVariantMap first = rows.first().toMap();
    QCOMPARE(first.value(QStringLiteral("id")).toString(),
             QStringLiteral("nav.today"));
    QCOMPARE(first.value(QStringLiteral("sequence")).toString(),
             QStringLiteral("Ctrl+1"));
    QCOMPARE(first.value(QStringLiteral("label")).toString(),
             QStringLiteral("Today"));
    QCOMPARE(first.value(QStringLiteral("enabled")).toBool(), true);
}

void TstActionRegistry::enabledActionsAreEmptyWithoutAKeyboard()
{
    // The whole of gap S29: on a device with no keyboard, no chord is live.
    QObject owner;
    ActionRegistry registry(withKeyboard(false, &owner), nullptr);
    QVERIFY(registry.enabledActions().isEmpty());
    QCOMPARE(registry.actions().size(), ActionCatalogue::all().size());
    for (const QVariant &row : registry.actions())
        QVERIFY(!row.toMap().value(QStringLiteral("enabled")).toBool());
}

void TstActionRegistry::enabledActionsAppearWhenAKeyboardDoes()
{
    QObject owner;
    ActionRegistry registry(withKeyboard(true, &owner), nullptr);
    QStringList ids;
    for (const QVariant &row : registry.enabledActions())
        ids.append(row.toMap().value(QStringLiteral("id")).toString());
    QVERIFY(ids.contains(QStringLiteral("skin.cycle")));
    QVERIFY(ids.contains(QStringLiteral("nav.plan")));
    // Brief 21: Money tab is registered, so nav.money is enabled.
    QVERIFY(ids.contains(QStringLiteral("nav.money")));
    // Ctrl+K has no implementation.
    QVERIFY(!ids.contains(QStringLiteral("search.command")));
}

void TstActionRegistry::aCapabilityChangeRepaintsTheList()
{
    QObject owner;
    auto *caps = withKeyboard(false, &owner);
    ActionRegistry registry(caps, nullptr);
    QSignalSpy spy(&registry, &ActionRegistry::actionsChanged);
    QVERIFY(registry.enabledActions().isEmpty());
    caps->setHasKeyboardForTest(true);
    QCOMPARE(spy.count(), 1);
    QVERIFY(!registry.enabledActions().isEmpty());
}

void TstActionRegistry::triggerEmitsTheActivatedId()
{
    QObject owner;
    ActionRegistry registry(withKeyboard(true, &owner), nullptr);
    QSignalSpy spy(&registry, &ActionRegistry::activated);
    QVERIFY(registry.trigger(QStringLiteral("skin.cycle")));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().first().toString(), QStringLiteral("skin.cycle"));
}

void TstActionRegistry::triggerRefusesADisabledAction()
{
    // A disabled action that still fires is worse than no action at all: the
    // shell would move to an unbuilt action.
    QObject owner;
    ActionRegistry registry(withKeyboard(true, &owner), nullptr);
    QSignalSpy spy(&registry, &ActionRegistry::activated);
    // Brief 21: nav.money is enabled, search.command and create.item are disabled.
    QVERIFY(registry.trigger(QStringLiteral("nav.money")));
    QCOMPARE(spy.count(), 1);
    QVERIFY(!registry.trigger(QStringLiteral("search.command")));
    QVERIFY(!registry.trigger(QStringLiteral("create.item")));
    QCOMPARE(spy.count(), 1);

    ActionRegistry noKeyboard(withKeyboard(false, &owner), nullptr);
    QSignalSpy quiet(&noKeyboard, &ActionRegistry::activated);
    QVERIFY(!noKeyboard.trigger(QStringLiteral("skin.cycle")));
    QCOMPARE(quiet.count(), 0);
}

void TstActionRegistry::triggerRefusesAnUnknownAction()
{
    QObject owner;
    ActionRegistry registry(withKeyboard(true, &owner), nullptr);
    QSignalSpy spy(&registry, &ActionRegistry::activated);
    QVERIFY(!registry.trigger(QStringLiteral("nope")));
    QVERIFY(!registry.trigger(QString()));
    QCOMPARE(spy.count(), 0);
}

void TstActionRegistry::destinationForResolvesTheTabToOpen()
{
    QObject owner;
    ActionRegistry registry(withKeyboard(true, &owner), nullptr);
    QCOMPARE(registry.destinationFor(QStringLiteral("nav.plan")),
             QStringLiteral("plan"));
    QCOMPARE(registry.destinationFor(QStringLiteral("skin.cycle")), QString());
    QCOMPARE(registry.destinationFor(QStringLiteral("nope")), QString());
}

QTEST_MAIN(TstActionRegistry)
#include "tst_action_registry.moc"
