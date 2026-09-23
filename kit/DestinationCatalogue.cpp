#include "DestinationCatalogue.h"

// The tables are normative and never change at runtime, so each is built once
// and shared, exactly as SkinCatalogue does.
//
// The assignment-per-field shape is deliberate and is not verbosity for its own
// sake: client/tools/word_budget_check.py reads the nav labels and the stub
// lines straight out of this file, the way it used to read Destinations.qml, so
// every visible word still passes the chrome budget.

const QVector<DestinationRow> &DestinationCatalogue::destinations()
{
    static const QVector<DestinationRow> rows = [] {
        QVector<DestinationRow> rows;

        DestinationRow today;
        today.id = QStringLiteral("today");
        today.label = QStringLiteral("Today");
        today.ordinal = 1;
        rows.push_back(today);

        DestinationRow plan;
        plan.id = QStringLiteral("plan");
        plan.label = QStringLiteral("Plan");
        plan.ordinal = 2;
        rows.push_back(plan);

        DestinationRow prepare;
        prepare.id = QStringLiteral("prepare");
        prepare.label = QStringLiteral("Prepare");
        prepare.ordinal = 3;
        rows.push_back(prepare);

        DestinationRow money;
        money.id = QStringLiteral("money");
        money.label = QStringLiteral("Money");
        money.ordinal = 4;
        rows.push_back(money);

        DestinationRow memories;
        memories.id = QStringLiteral("memories");
        memories.label = QStringLiteral("Memories");
        memories.ordinal = 5;
        rows.push_back(memories);

        return rows;
    }();
    return rows;
}

const QVector<TabRow> &DestinationCatalogue::tabs()
{
    static const QVector<TabRow> rows = [] {
        QVector<TabRow> rows;

        TabRow today;
        today.id = QStringLiteral("today");
        today.label = QStringLiteral("Today");
        today.page = QStringLiteral("today");
        today.stubLine = QStringLiteral("");
        today.destination = QStringLiteral("today");
        rows.push_back(today);

        // Brief 16. Ports is the land-day list, which app-spec 4.1 files
        // under Plan.
        TabRow ports;
        ports.id = QStringLiteral("ports");
        ports.label = QStringLiteral("Ports");
        ports.page = QStringLiteral("ports");
        ports.stubLine = QStringLiteral("");
        ports.destination = QStringLiteral("plan");
        rows.push_back(ports);

        // Brief 17. Packing is one of Prepare's modules.
        TabRow pack;
        pack.id = QStringLiteral("pack");
        pack.label = QStringLiteral("Pack");
        pack.page = QStringLiteral("pack");
        pack.stubLine = QStringLiteral("");
        pack.destination = QStringLiteral("prepare");
        rows.push_back(pack);

        // Brief 21. Money destination and cash planner.
        TabRow money;
        money.id = QStringLiteral("money");
        money.label = QStringLiteral("Money");
        money.page = QStringLiteral("money");
        money.stubLine = QStringLiteral("");
        money.destination = QStringLiteral("money");
        rows.push_back(money);

        TabRow memories;
        memories.id = QStringLiteral("memories");
        memories.label = QStringLiteral("Memories");
        memories.page = QStringLiteral("memories");
        memories.stubLine = QStringLiteral("");
        memories.destination = QStringLiteral("memories");
        rows.push_back(memories);

        return rows;
    }();
    return rows;
}

const QVector<OverlayRow> &DestinationCatalogue::overlays()
{
    static const QVector<OverlayRow> rows = [] {
        QVector<OverlayRow> rows;

        // Brief 13. Leave-by is a push from Today, never a tab.
        OverlayRow leaveby;
        leaveby.id = QStringLiteral("leaveby");
        leaveby.overTab = QStringLiteral("today");
        rows.push_back(leaveby);

        // Brief 15. Capture is reached from Today's capture control.
        OverlayRow capture;
        capture.id = QStringLiteral("capture");
        capture.overTab = QStringLiteral("today");
        rows.push_back(capture);

        // Brief 19 PR 6. The proposed-share gallery, opened from Memories'
        // `Share this day with the trip`. It rests over Memories because that
        // is the tab the traveler left to promote a day; `--page screening`
        // still reaches it, and lands on the same bar.
        OverlayRow screening;
        screening.id = QStringLiteral("screening");
        screening.overTab = QStringLiteral("memories");
        rows.push_back(screening);

        // Brief 22 K1. Pre-trip readiness is the second half of the Prepare
        // destination, reached by the segmented control on the pack tab or
        // directly by `--page readiness`. It sits over Pack because that is the
        // base tab that already paints the Prepare destination.
        OverlayRow readiness;
        readiness.id = QStringLiteral("readiness");
        readiness.overTab = QStringLiteral("pack");
        rows.push_back(readiness);

        // Brief 20 K1, K2. In Town plans the places you spend money ashore
        // (a port town or a multi-day city stay). It rests over Ports (Plan destination).
        OverlayRow intown;
        intown.id = QStringLiteral("intown");
        intown.overTab = QStringLiteral("ports");
        rows.push_back(intown);

        // The §2.7 skin-category map's settings screen. One control, no nav
        // row: `--page settings` reaches it, the way Leave-by and Capture do,
        // resting over Today.
        OverlayRow settings;
        settings.id = QStringLiteral("settings");
        settings.overTab = QStringLiteral("today");
        rows.push_back(settings);

        return rows;
    }();
    return rows;
}

QStringList DestinationCatalogue::destinationIds()
{
    QStringList ids;
    ids.reserve(destinations().size());
    for (const DestinationRow &row : destinations())
        ids.append(row.id);
    return ids;
}

QStringList DestinationCatalogue::tabIds()
{
    QStringList ids;
    ids.reserve(tabs().size());
    for (const TabRow &row : tabs())
        ids.append(row.id);
    return ids;
}

QStringList DestinationCatalogue::overlayIds()
{
    QStringList ids;
    ids.reserve(overlays().size());
    for (const OverlayRow &row : overlays())
        ids.append(row.id);
    return ids;
}

// Every lookup below answers "not in this table" as an empty row, an empty
// string or -1. It used to answer with the first row, which is Today, so a
// mistyped id painted a real screen and nothing said otherwise. The caller that
// wants a default now writes it where a reader can see it.

DestinationRow DestinationCatalogue::destinationById(const QString &id)
{
    for (const DestinationRow &row : destinations()) {
        if (row.id == id)
            return row;
    }
    return {};
}

TabRow DestinationCatalogue::tabById(const QString &id)
{
    for (const TabRow &row : tabs()) {
        if (row.id == id)
            return row;
    }
    return {};
}

int DestinationCatalogue::indexOfTab(const QString &id)
{
    for (int i = 0; i < tabs().size(); ++i) {
        if (tabs().at(i).id == id)
            return i;
    }
    return -1;
}

bool DestinationCatalogue::hasTab(const QString &id)
{
    // Walks the table rather than reading tabById(id).id, which now answers an
    // empty row: an empty id would otherwise compare equal to its own miss.
    return indexOfTab(id) >= 0;
}

bool DestinationCatalogue::hasOverlay(const QString &id)
{
    for (const OverlayRow &row : overlays()) {
        if (row.id == id)
            return true;
    }
    return false;
}

bool DestinationCatalogue::hasPage(const QString &id)
{
    return hasTab(id) || hasOverlay(id);
}

QString DestinationCatalogue::tabUnder(const QString &pageId)
{
    if (hasTab(pageId))
        return pageId;
    for (const OverlayRow &row : overlays()) {
        if (row.id == pageId)
            return row.overTab;
    }
    return {};
}

QString DestinationCatalogue::unknownPageMessage(const QString &id)
{
    QStringList pages = tabIds();
    pages.append(overlayIds());
    return QStringLiteral("--page %1 is not a page. Pages are: %2")
            .arg(id, pages.join(QStringLiteral(", ")));
}

QString DestinationCatalogue::tabForDestination(const QString &destinationId)
{
    for (const TabRow &row : tabs()) {
        if (row.destination == destinationId)
            return row.id;
    }
    return {};
}
