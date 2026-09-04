#pragma once

#include <QString>
#include <QVector>

// TDD 01 6.4.5, step 3.9, gap S29. app-spec 3.4 makes the keyboard set a
// Windows feature and names nine chords; the client had one hardcoded
// `Shortcut` in main.qml, and it fired on Android too.
//
// The navigation rows are DERIVED from DestinationCatalogue, not written out
// again, so the destination table stays the one place a destination is named
// and a sixth destination arrives with its own Ctrl+6.

/// One keyboard action.
///
/// `enabledWhen` is a named condition, never a lambda in a table:
///   "keyboard"    - live wherever a keyboard exists.
///   "destination" - live when a keyboard exists AND this build has a screen
///                   filed under `destination`.
///   "unbuilt"     - declared by app-spec 3.4, no implementation yet, so never
///                   live. Declaring it is what stops a screen inventing its
///                   own binding for the same chord.
///
/// `scopeClass` is where the action belongs: "window", "destination", "editor".
struct ActionRow {
    QString id;
    QString label;
    QString defaultSequence;
    QString enabledWhen;
    QString scopeClass;
    QString destination; // navigation rows only; empty otherwise
};

// Normative action table - app-spec 3.4
class ActionCatalogue
{
public:
    /// Every action, navigation rows first, in Ctrl+1..Ctrl+N order.
    static const QVector<ActionRow> &all();
    /// An unknown id reads as an EMPTY row, never as the first one: a caller
    /// asking for an action that does not exist must not be handed another.
    static ActionRow byId(const QString &id);
    /// The one place `enabledWhen` is interpreted.
    static bool isEnabled(const ActionRow &row, bool hasKeyboard);
};
