#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// TDD 01 step 3.8, gap S23. The destination table used to live only in
// app/qml/Destinations.qml, so no ViewModel could read it and app-spec 3.4's
// Ctrl+1..Ctrl+5 had nothing to bind. It is C++ data now, and it is two
// tables, because the product has two questions and one answer each:
//
//   destinations()  the five app-spec 4.1 destinations. Normative. This is
//                   what a keyboard shortcut addresses and what a module is
//                   filed under.
//   tabs()          the nav rows this build actually paints. Each one names
//                   the destination it files under, so the two never drift.
//
// Today the shipped bar is Today / Ports / Pack / Memories, which is Briefs
// 16 and 17's own wording, and Money has no screen. Renaming the bar to the
// five app-spec words is a product decision, not a refactor, so this table
// records the mapping rather than making that call quietly.

/// One app-spec 4.1 destination. `ordinal` is its Ctrl+<n> position.
struct DestinationRow {
    QString id;
    QString label;
    int ordinal{0};
};

/// One nav row this build paints. `destination` is the app-spec destination it
/// files under; `page` is the screen the shell loads; `stubLine` is the one
/// line a destination with no screen shows, and is empty on a built one.
struct TabRow {
    QString id;
    QString label;
    QString page;
    QString stubLine;
    QString destination;
};

// Normative destination table - app-spec 4.1 and 3.4
class DestinationCatalogue
{
public:
    /// The five, in Ctrl+1..Ctrl+5 order. Built once and shared.
    static const QVector<DestinationRow> &destinations();
    /// The nav rows this build paints, in bar order.
    static const QVector<TabRow> &tabs();

    static QStringList destinationIds();
    static QStringList tabIds();

    /// Unknown or empty reads as the first row, which is Today. The shell
    /// resolves `--page` through these, so an overlay id (leaveby, capture,
    /// screening) has to land on Today rather than on a blank stack index.
    static DestinationRow destinationById(const QString &id);
    static TabRow tabById(const QString &id);

    /// The bar position of a tab id. Unknown reads as 0.
    static int indexOfTab(const QString &id);
    /// True only for an id that really is a tab.
    static bool hasTab(const QString &id);
    /// The tab that carries a destination, or an empty string when this build
    /// has no screen for it. Money is the honest empty answer today.
    static QString tabForDestination(const QString &destinationId);
};
