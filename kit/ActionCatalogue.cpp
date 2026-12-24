#include "ActionCatalogue.h"

#include "DestinationCatalogue.h"

namespace {

ActionRow declared(const QString &id, const QString &label,
                   const QString &sequence, const QString &scopeClass,
                   const QString &enabledWhen)
{
    ActionRow row;
    row.id = id;
    row.label = label;
    row.defaultSequence = sequence;
    row.enabledWhen = enabledWhen;
    row.scopeClass = scopeClass;
    return row;
}

} // namespace

const QVector<ActionRow> &ActionCatalogue::all()
{
    static const QVector<ActionRow> rows = [] {
        QVector<ActionRow> rows;

        // Navigation, derived. The destination table owns the id, the label and
        // the order; this loop owns only the chord shape.
        for (const DestinationRow &dest : DestinationCatalogue::destinations()) {
            ActionRow row;
            row.id = QStringLiteral("nav.") + dest.id;
            row.label = dest.label;
            row.defaultSequence =
                QStringLiteral("Ctrl+") + QString::number(dest.ordinal);
            row.enabledWhen = QStringLiteral("destination");
            row.scopeClass = QStringLiteral("destination");
            row.destination = dest.id;
            rows.push_back(row);
        }

        // The one window action this build implements. Brief 06 K14: Ctrl+T
        // cycles the skin, and the look-lock capture drives it.
        ActionRow cycle;
        cycle.id = QStringLiteral("skin.cycle");
        cycle.label = QStringLiteral("Cycle skin");
        cycle.defaultSequence = QStringLiteral("Ctrl+T");
        cycle.enabledWhen = QStringLiteral("keyboard");
        cycle.scopeClass = QStringLiteral("window");
        rows.push_back(cycle);

        // app-spec 3.4. These three are answered by the desktop shell:
        // Ctrl+K opens the command search, Ctrl+N opens the active module's
        // create sheet, Ctrl+S commits the open editor or flushes sync.
        rows.push_back(declared(QStringLiteral("search.command"),
                                QStringLiteral("Command search"),
                                QStringLiteral("Ctrl+K"),
                                QStringLiteral("window"),
                                QStringLiteral("keyboard")));
        rows.push_back(declared(QStringLiteral("create.item"),
                                QStringLiteral("Create"),
                                QStringLiteral("Ctrl+N"),
                                QStringLiteral("destination"),
                                QStringLiteral("keyboard")));
        rows.push_back(declared(QStringLiteral("commit.editor"),
                                QStringLiteral("Commit"),
                                QStringLiteral("Ctrl+S"),
                                QStringLiteral("editor"),
                                QStringLiteral("keyboard")));
        // Declared but no scope switcher screen ships yet.
        rows.push_back(declared(QStringLiteral("scope.switch"),
                                QStringLiteral("Switch scope"),
                                QStringLiteral("Ctrl+Shift+S"),
                                QStringLiteral("window"),
                                QStringLiteral("unbuilt")));

        return rows;
    }();
    return rows;
}

ActionRow ActionCatalogue::byId(const QString &id)
{
    for (const ActionRow &row : all()) {
        if (row.id == id)
            return row;
    }
    return {};
}

bool ActionCatalogue::isEnabled(const ActionRow &row, bool hasKeyboard)
{
    // app-spec 3.4: the whole set is a keyboard feature. This is the guard gap
    // S29 names - the old hardcoded shortcut had none and fired on Android.
    if (!hasKeyboard)
        return false;
    if (row.enabledWhen == QLatin1String("keyboard"))
        return true;
    if (row.enabledWhen == QLatin1String("destination")) {
        return !DestinationCatalogue::tabForDestination(row.destination)
                    .isEmpty();
    }
    // "unbuilt", and anything a later row invents without saying what it means.
    return false;
}
