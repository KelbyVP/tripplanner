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

DestinationRow DestinationCatalogue::destinationById(const QString &id)
{
    for (const DestinationRow &row : destinations()) {
        if (row.id == id)
            return row;
    }
    return destinations().first();
}

TabRow DestinationCatalogue::tabById(const QString &id)
{
    for (const TabRow &row : tabs()) {
        if (row.id == id)
            return row;
    }
    return tabs().first();
}

int DestinationCatalogue::indexOfTab(const QString &id)
{
    for (int i = 0; i < tabs().size(); ++i) {
        if (tabs().at(i).id == id)
            return i;
    }
    return 0;
}

bool DestinationCatalogue::hasTab(const QString &id)
{
    return tabById(id).id == id;
}

QString DestinationCatalogue::tabForDestination(const QString &destinationId)
{
    for (const TabRow &row : tabs()) {
        if (row.destination == destinationId)
            return row.id;
    }
    return {};
}
