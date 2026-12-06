#include "SettingsModel.h"
#include "QmlSingleton.h"

#include "SkinCatalogue.h"

#include <QQmlEngine>
#include "AppPaths.h"

namespace {

SettingsModel::LeaveByDemoHook &demoHook()
{
    static SettingsModel::LeaveByDemoHook hook = nullptr;
    return hook;
}

} // namespace

SettingsModel::SettingsModel(QObject *parent)
    : QObject(parent)
    // An empty root does no I/O. Production injects the store root once, in
    // instance() — the only caller that may name a path.
    , m_map(QString())
{
}

SettingsModel *SettingsModel::instance()
{
    static SettingsModel *const settings = [] {
        auto *const settings = new SettingsModel(nullptr);
        // After main() sets org + app, AppDataLocation is
        // …/TripPlanner/TripPlanner; the map's file lands in skin/ beneath it.
        settings->m_map.setStoreRoot(
                AppPaths::appData());
        return settings;
    }();
    return settings;
}

SettingsModel *SettingsModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<SettingsModel>(engine, [] { return SettingsModel::instance(); });
}

QString SettingsModel::labelFor(const QString &categoryId) const
{
    QString label;
    for (const SkinCategoryMap::Row &row : SkinCategoryMap::rows()) {
        if (row.id == categoryId) {
            label = row.label;
            break;
        }
    }
    // Every caller names a row of the table in SettingsModel.h.
    Q_ASSERT(!label.isEmpty());
    return label;
}

QVariantList SettingsModel::categories() const
{
    QVariantList rows;
    for (const SkinCategoryMap::Row &row : SkinCategoryMap::rows()) {
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), row.id);
        entry.insert(QStringLiteral("label"), row.label);
        const QString skinId = m_map.skinFor(row.id);
        entry.insert(QStringLiteral("skinId"), skinId);
        entry.insert(QStringLiteral("skinName"),
                     skinId.isEmpty() ? QString()
                                      : SkinCatalogue::byId(skinId).name);
        rows.push_back(entry);
    }
    return rows;
}

QVariantList SettingsModel::skinChoices() const
{
    QVariantList choices;
    for (const SkinTokens &skin : SkinCatalogue::all()) {
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), skin.id);
        entry.insert(QStringLiteral("name"), skin.name);
        choices.push_back(entry);
    }
    return choices;
}

void SettingsModel::setCategorySkin(const QString &categoryId, const QString &skinId)
{
    if (!m_map.setCategorySkin(categoryId, skinId))
        return;
    emit categoriesChanged();
}

void SettingsModel::resetMap()
{
    m_map.reset();
    emit categoriesChanged();
}

void SettingsModel::setLeaveByDemoHook(LeaveByDemoHook hook)
{
    demoHook() = hook;
}

void SettingsModel::previewLeaveByDemo(const QString &state)
{
    const LeaveByDemoHook hook = demoHook();
    if (hook)
        hook(state);
}
