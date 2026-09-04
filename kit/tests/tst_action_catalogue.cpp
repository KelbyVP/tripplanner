// TDD 01 6.4.5, step 3.9, gap S29. One hardcoded Shortcut lived in main.qml and
// it fired on Android, where app-spec 3.4 makes the whole shortcut set a Windows
// feature. The action table lives here, and the navigation rows are DERIVED from
// the destination table, so a sixth destination brings its own Ctrl+6 with it.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "ActionCatalogue.h"
#include "DestinationCatalogue.h"

class TstActionCatalogue : public QObject
{
    Q_OBJECT

private slots:
    void everyRowCarriesAWholeDefinition();
    void idsAreUnique();
    void sequencesAreUnique();
    void navigationRowsComeFromTheDestinationTable();
    void navigationSequencesAreCtrlOneToCtrlFive();
    void skinCycleIsTheOneWindowActionThatShips();
    void appSpecShortcutsAreDeclaredEvenWhereUnbuilt();
    void nothingIsEnabledWithoutAKeyboard();
    void aDestinationWithNoScreenHasADisabledShortcut();
    void anUnbuiltActionIsNeverEnabled();
    void unknownIdReadsAsAnEmptyRow();
    void destinationForNamesOnlyNavigationRows();
};

void TstActionCatalogue::everyRowCarriesAWholeDefinition()
{
    QVERIFY(!ActionCatalogue::all().isEmpty());
    for (const ActionRow &row : ActionCatalogue::all()) {
        QVERIFY2(!row.id.isEmpty(), qPrintable(row.id));
        QVERIFY2(!row.label.isEmpty(), qPrintable(row.id));
        QVERIFY2(!row.defaultSequence.isEmpty(), qPrintable(row.id));
        QVERIFY2(!row.enabledWhen.isEmpty(), qPrintable(row.id));
        QVERIFY2(!row.scopeClass.isEmpty(), qPrintable(row.id));
    }
}

void TstActionCatalogue::idsAreUnique()
{
    QSet<QString> seen;
    for (const ActionRow &row : ActionCatalogue::all()) {
        QVERIFY2(!seen.contains(row.id), qPrintable(row.id));
        seen.insert(row.id);
    }
}

void TstActionCatalogue::sequencesAreUnique()
{
    // Two actions on one chord is a defect the platform resolves silently, by
    // firing whichever shortcut was created first.
    QSet<QString> seen;
    for (const ActionRow &row : ActionCatalogue::all()) {
        QVERIFY2(!seen.contains(row.defaultSequence),
                 qPrintable(row.id + QLatin1Char(' ') + row.defaultSequence));
        seen.insert(row.defaultSequence);
    }
}

void TstActionCatalogue::navigationRowsComeFromTheDestinationTable()
{
    // The proof that this is derivation and not a second list: every
    // destination has exactly one row, with the destination's own label.
    for (const DestinationRow &dest : DestinationCatalogue::destinations()) {
        const ActionRow row =
            ActionCatalogue::byId(QStringLiteral("nav.") + dest.id);
        QCOMPARE(row.id, QStringLiteral("nav.") + dest.id);
        QCOMPARE(row.label, dest.label);
        QCOMPARE(row.destination, dest.id);
        QCOMPARE(row.scopeClass, QStringLiteral("destination"));
    }
}

void TstActionCatalogue::navigationSequencesAreCtrlOneToCtrlFive()
{
    // app-spec 3.4: Ctrl+1 .. Ctrl+5 move to the five destinations, in order.
    QStringList sequences;
    for (const ActionRow &row : ActionCatalogue::all()) {
        if (!row.destination.isEmpty())
            sequences.append(row.defaultSequence);
    }
    const QStringList expected{
        QStringLiteral("Ctrl+1"), QStringLiteral("Ctrl+2"),
        QStringLiteral("Ctrl+3"), QStringLiteral("Ctrl+4"),
        QStringLiteral("Ctrl+5"),
    };
    QCOMPARE(sequences, expected);
}

void TstActionCatalogue::skinCycleIsTheOneWindowActionThatShips()
{
    const ActionRow row = ActionCatalogue::byId(QStringLiteral("skin.cycle"));
    QCOMPARE(row.defaultSequence, QStringLiteral("Ctrl+T"));
    QCOMPARE(row.scopeClass, QStringLiteral("window"));
    QVERIFY(ActionCatalogue::isEnabled(row, true));
}

void TstActionCatalogue::appSpecShortcutsAreDeclaredEvenWhereUnbuilt()
{
    // app-spec 3.4 names five more chords. Declaring them here, disabled with a
    // stated reason, is what stops a later screen inventing its own Ctrl+K.
    for (const QString &id : {QStringLiteral("search.command"),
                              QStringLiteral("create.item"),
                              QStringLiteral("commit.editor"),
                              QStringLiteral("scope.switch")}) {
        const ActionRow row = ActionCatalogue::byId(id);
        QCOMPARE(row.id, id);
        QCOMPARE(row.enabledWhen, QStringLiteral("unbuilt"));
    }
    QCOMPARE(ActionCatalogue::byId(QStringLiteral("search.command")).defaultSequence,
             QStringLiteral("Ctrl+K"));
    QCOMPARE(ActionCatalogue::byId(QStringLiteral("scope.switch")).defaultSequence,
             QStringLiteral("Ctrl+Shift+S"));
}

void TstActionCatalogue::nothingIsEnabledWithoutAKeyboard()
{
    // Gap S29 in one case: the shortcut used to fire on Android.
    for (const ActionRow &row : ActionCatalogue::all())
        QVERIFY2(!ActionCatalogue::isEnabled(row, false), qPrintable(row.id));
}

void TstActionCatalogue::aDestinationWithNoScreenHasADisabledShortcut()
{
    // Money is an app-spec destination this build has no screen for, so Ctrl+4
    // exists, is listed, and does nothing. It becomes live when a tab files
    // under it - a table row, not a code change.
    const ActionRow money = ActionCatalogue::byId(QStringLiteral("nav.money"));
    QCOMPARE(money.defaultSequence, QStringLiteral("Ctrl+4"));
    QVERIFY(!ActionCatalogue::isEnabled(money, true));

    const ActionRow plan = ActionCatalogue::byId(QStringLiteral("nav.plan"));
    QVERIFY(ActionCatalogue::isEnabled(plan, true));
}

void TstActionCatalogue::anUnbuiltActionIsNeverEnabled()
{
    const ActionRow row = ActionCatalogue::byId(QStringLiteral("search.command"));
    QVERIFY(!ActionCatalogue::isEnabled(row, true));
    QVERIFY(!ActionCatalogue::isEnabled(row, false));
}

void TstActionCatalogue::unknownIdReadsAsAnEmptyRow()
{
    // Not the first row: a caller asking for an action that does not exist must
    // not silently receive a different one.
    const ActionRow row = ActionCatalogue::byId(QStringLiteral("nope"));
    QVERIFY(row.id.isEmpty());
    QVERIFY(!ActionCatalogue::isEnabled(row, true));
}

void TstActionCatalogue::destinationForNamesOnlyNavigationRows()
{
    QCOMPARE(ActionCatalogue::byId(QStringLiteral("nav.memories")).destination,
             QStringLiteral("memories"));
    QCOMPARE(ActionCatalogue::byId(QStringLiteral("skin.cycle")).destination,
             QString());
}

QTEST_MAIN(TstActionCatalogue)
#include "tst_action_catalogue.moc"
