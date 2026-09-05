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
//   overlays()      the pages this build has that are not tabs - leave-by,
//                   capture, screening. A traveler is pushed to one; nobody
//                   browses to it.
//
// The third table exists because without it the other two could not tell a page
// that really exists and has no tab from an id that exists nowhere. Both used to
// answer with the first row, so `--page screeening` painted Today and looked
// like a working build.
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

/// One page this build has that is not a tab. `overTab` is the tab the stack
/// rests on beneath it - an overlay covers a page, it does not replace the bar.
/// It carries no label on purpose: an overlay is addressed by id and is never
/// painted on the nav bar, so it is not chrome the word budget counts.
struct OverlayRow {
    QString id;
    QString overTab;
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
    /// The pages this build has that are not tabs, in no significant order.
    static const QVector<OverlayRow> &overlays();

    static QStringList destinationIds();
    static QStringList tabIds();
    static QStringList overlayIds();

    /// The row for an id, or a default-constructed row with an empty `id` when
    /// the table does not carry it. An id the catalogue does not know is
    /// answered as unknown, never as the first row: a mistyped destination has
    /// to be refusable, and Today is what a silent one used to look like.
    static DestinationRow destinationById(const QString &id);
    static TabRow tabById(const QString &id);

    /// The bar position of a tab id, or -1 when the id is not a tab.
    static int indexOfTab(const QString &id);
    /// True only for an id that really is a tab.
    static bool hasTab(const QString &id);
    /// True only for an id that really is an overlay page.
    static bool hasOverlay(const QString &id);
    /// True for any page this build has - a tab or an overlay. This is what
    /// `--page` is checked against, so a typo is refused at the one place a
    /// page id arrives from outside.
    static bool hasPage(const QString &id);
    /// The tab the stack shows for a page: the tab itself for a tab, the tab it
    /// sits over for an overlay, and an empty string for an id that is neither.
    static QString tabUnder(const QString &pageId);
    /// The one-line refusal a caller prints for a page id that is not a page.
    /// It names the id and every page there is.
    static QString unknownPageMessage(const QString &id);
    /// The tab that carries a destination, or an empty string when this build
    /// has no screen for it. Money is the honest empty answer today.
    static QString tabForDestination(const QString &destinationId);
};
