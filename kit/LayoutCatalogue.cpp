#include "LayoutCatalogue.h"

#include <cmath>

const QVector<LayoutProfile> &LayoutCatalogue::all()
{
    static const QVector<LayoutProfile> rows = [] {
        QVector<LayoutProfile> rows;

        // Phone, portrait. One pane, bottom navigation bar, sheets rise.
        LayoutProfile compact;
        compact.sizeClass = QStringLiteral("compact");
        compact.minWidthDp = 0;
        compact.paneCount = 1;
        compact.navStyle = QStringLiteral("bottom");
        compact.sheetStyle = QStringLiteral("bottom");
        compact.screenMarginDp = 16;
        rows.push_back(compact);

        // Phone landscape, tablet, small desktop window. Two panes, left rail.
        // The sheet still rises: app-spec 2.5 centres it only on the wide
        // layout, and 3.1 names the dialog behaviour on Expanded alone.
        LayoutProfile medium;
        medium.sizeClass = QStringLiteral("medium");
        medium.minWidthDp = 600;
        medium.paneCount = 2;
        medium.navStyle = QStringLiteral("rail");
        medium.sheetStyle = QStringLiteral("bottom");
        medium.screenMarginDp = 24;
        rows.push_back(medium);

        // Windows desktop. Nav rail, list pane, detail pane.
        LayoutProfile expanded;
        expanded.sizeClass = QStringLiteral("expanded");
        expanded.minWidthDp = 1040;
        expanded.paneCount = 3;
        expanded.navStyle = QStringLiteral("rail");
        expanded.sheetStyle = QStringLiteral("dialog");
        expanded.screenMarginDp = 24;
        rows.push_back(expanded);

        return rows;
    }();
    return rows;
}

QStringList LayoutCatalogue::sizeClasses()
{
    QStringList names;
    names.reserve(all().size());
    for (const LayoutProfile &row : all())
        names.append(row.sizeClass);
    return names;
}

LayoutProfile LayoutCatalogue::forWidth(qreal widthDp)
{
    // A width that is not a number cannot be compared, so it takes the same
    // answer as an unshown window rather than falling through the loop.
    if (std::isnan(widthDp))
        return all().first();
    LayoutProfile chosen = all().first();
    for (const LayoutProfile &row : all()) {
        if (widthDp >= row.minWidthDp)
            chosen = row;
    }
    return chosen;
}

LayoutProfile LayoutCatalogue::bySizeClass(const QString &sizeClass)
{
    for (const LayoutProfile &row : all()) {
        if (row.sizeClass == sizeClass)
            return row;
    }
    return all().first();
}

qreal LayoutCatalogue::clampTextScale(qreal scale)
{
    if (std::isnan(scale))
        return 1.0;
    if (scale < 1.0)
        return 1.0;
    if (scale > 2.0)
        return 2.0;
    return scale;
}
