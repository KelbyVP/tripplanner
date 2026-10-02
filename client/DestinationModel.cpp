#include "DestinationModel.h"

#include "../app/StartupClock.h"

#include "DestinationCatalogue.h"

#include <QSettings>

namespace {

QVariantMap mapOf(const TabRow &row)
{
    return QVariantMap{
        {QStringLiteral("id"), row.id},
        {QStringLiteral("label"), row.label},
        {QStringLiteral("page"), row.page},
        {QStringLiteral("stubLine"), row.stubLine},
        {QStringLiteral("destination"), row.destination},
    };
}

QVariantMap mapOf(const DestinationRow &row)
{
    return QVariantMap{
        {QStringLiteral("id"), row.id},
        {QStringLiteral("label"), row.label},
        {QStringLiteral("ordinal"), row.ordinal},
    };
}

} // namespace

DestinationModel::DestinationModel(QObject *parent)
    : QObject(parent)
{
}

DestinationModel *DestinationModel::create(QQmlEngine *, QJSEngine *)
{
    StartupClock::instance().mark(QStringLiteral("dest_create"));
    // One instance for every engine, on C++ ownership. The table is stateless,
    // but a per-engine instance would still be a second object answering one
    // question, and the shortcut set and the nav bar must agree.
    static DestinationModel *instance = nullptr;
    if (!instance)
        instance = new DestinationModel(nullptr);
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

QVariantList DestinationModel::tabs() const
{
    QVariantList rows;
    rows.reserve(DestinationCatalogue::tabs().size());
    for (const TabRow &row : DestinationCatalogue::tabs())
        rows.append(mapOf(row));
    return rows;
}

QVariantList DestinationModel::destinations() const
{
    QVariantList rows;
    rows.reserve(DestinationCatalogue::destinations().size());
    for (const DestinationRow &row : DestinationCatalogue::destinations())
        rows.append(mapOf(row));
    return rows;
}

QStringList DestinationModel::overlays() const
{
    return DestinationCatalogue::overlayIds();
}

QVariantMap DestinationModel::tabOf(const QString &id) const
{
    return mapOf(DestinationCatalogue::tabById(id));
}

bool DestinationModel::has(const QString &id) const
{
    return DestinationCatalogue::hasTab(id);
}

bool DestinationModel::hasPage(const QString &id) const
{
    return DestinationCatalogue::hasPage(id);
}

QString DestinationModel::tabUnder(const QString &pageId) const
{
    return DestinationCatalogue::tabUnder(pageId);
}

int DestinationModel::indexOf(const QString &id) const
{
    return DestinationCatalogue::indexOfTab(id);
}

QString DestinationModel::tabForDestination(const QString &destinationId) const
{
    return DestinationCatalogue::tabForDestination(destinationId);
}

void DestinationModel::setLastDestination(const QString &dest)
{
    if (dest.isEmpty())
        return;
    QSettings settings(QStringLiteral("KelbyVP"), QStringLiteral("TripPlanner"));
    settings.setValue(QStringLiteral("last_destination"), dest);
}

QString DestinationModel::lastDestination()
{
    QSettings settings(QStringLiteral("KelbyVP"), QStringLiteral("TripPlanner"));
    return settings.value(QStringLiteral("last_destination"), QStringLiteral("today")).toString();
}

