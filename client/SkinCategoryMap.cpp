#include "SkinCategoryMap.h"

#include "JsonFileStore.h"
#include "SkinCatalogue.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace {

constexpr int kVersion = 1;

const QVector<SkinCategoryMap::Row> &table()
{
    // app-spec §2.7's proposal table, one row per line of it, in table order.
    // Rows 3 and 4 carry no default skin: the table proposes None there.
    // Row 8 is the leave-by rule — it matches the open screen and Sun alone.
    using Map = SkinCategoryMap;
    using Light = Map::Light;
    using Time = Map::Time;
    using Place = Map::Place;
    static const QVector<Map::Row> rows = [] {
        QVector<Map::Row> rows;

        Map::Row sunDayAtplace;
        sunDayAtplace.id = QStringLiteral("sun_day_atplace");
        sunDayAtplace.label = QStringLiteral("Sun ashore");
        sunDayAtplace.defaultSkinId = QStringLiteral("port");
        sunDayAtplace.light = Light::Sun;
        sunDayAtplace.times = {Time::Day};
        sunDayAtplace.place = Place::AtPlace;
        rows.push_back(sunDayAtplace);

        Map::Row sunDayIntransit;
        sunDayIntransit.id = QStringLiteral("sun_day_intransit");
        sunDayIntransit.label = QStringLiteral("Sun transit");
        sunDayIntransit.defaultSkinId = QStringLiteral("port");
        sunDayIntransit.light = Light::Sun;
        sunDayIntransit.times = {Time::Day};
        sunDayIntransit.place = Place::InTransit;
        rows.push_back(sunDayIntransit);

        Map::Row brightDayIntransit;
        brightDayIntransit.id = QStringLiteral("bright_day_intransit");
        brightDayIntransit.label = QStringLiteral("Bright cabin");
        brightDayIntransit.light = Light::Bright;
        brightDayIntransit.times = {Time::Day};
        brightDayIntransit.place = Place::InTransit;
        rows.push_back(brightDayIntransit);

        Map::Row indoorDayDuskAny;
        indoorDayDuskAny.id = QStringLiteral("indoor_day_dusk_any");
        indoorDayDuskAny.label = QStringLiteral("Indoor day");
        indoorDayDuskAny.light = Light::Indoor;
        indoorDayDuskAny.times = {Time::Day, Time::Dusk};
        rows.push_back(indoorDayDuskAny);

        Map::Row indoorNightIntransit;
        indoorNightIntransit.id = QStringLiteral("indoor_night_intransit");
        indoorNightIntransit.label = QStringLiteral("Night aboard");
        indoorNightIntransit.defaultSkinId = QStringLiteral("deck");
        indoorNightIntransit.light = Light::Indoor;
        indoorNightIntransit.times = {Time::Night};
        indoorNightIntransit.place = Place::InTransit;
        rows.push_back(indoorNightIntransit);

        Map::Row darkNightAtplace;
        darkNightAtplace.id = QStringLiteral("dark_night_atplace");
        darkNightAtplace.label = QStringLiteral("Dark pier");
        darkNightAtplace.defaultSkinId = QStringLiteral("night");
        darkNightAtplace.light = Light::Dark;
        darkNightAtplace.times = {Time::Night};
        darkNightAtplace.place = Place::AtPlace;
        rows.push_back(darkNightAtplace);

        Map::Row darkNightIntransit;
        darkNightIntransit.id = QStringLiteral("dark_night_intransit");
        darkNightIntransit.label = QStringLiteral("Dark transit");
        darkNightIntransit.defaultSkinId = QStringLiteral("deck");
        darkNightIntransit.light = Light::Dark;
        darkNightIntransit.times = {Time::Night};
        darkNightIntransit.place = Place::InTransit;
        rows.push_back(darkNightIntransit);

        Map::Row leavebySun;
        leavebySun.id = QStringLiteral("leaveby_sun");
        leavebySun.label = QStringLiteral("Leave-by sun");
        leavebySun.defaultSkinId = QStringLiteral("port");
        leavebySun.light = Light::Sun;
        leavebySun.leaveByScreen = true;
        rows.push_back(leavebySun);

        return rows;
    }();
    return rows;
}

bool isKnownCategory(const QString &id)
{
    for (const SkinCategoryMap::Row &row : table()) {
        if (row.id == id)
            return true;
    }
    return false;
}

} // namespace

const QVector<SkinCategoryMap::Row> &SkinCategoryMap::rows()
{
    return table();
}

SkinCategoryMap::SkinCategoryMap(const QString &storeRoot)
    : m_root(storeRoot)
{
    load();
}

void SkinCategoryMap::setStoreRoot(const QString &storeRoot)
{
    m_root = storeRoot;
    m_overrides.clear();
    load();
}

QString SkinCategoryMap::filePath() const
{
    if (m_root.isEmpty())
        return QString();
    return m_root + QStringLiteral("/skin/category-map.json");
}

QString SkinCategoryMap::skinFor(const QString &categoryId) const
{
    for (const Row &row : table()) {
        if (row.id != categoryId)
            continue;
        const auto it = m_overrides.constFind(categoryId);
        if (it != m_overrides.cend())
            return it.value();
        return row.defaultSkinId;
    }
    return QString();
}

bool SkinCategoryMap::setCategorySkin(const QString &categoryId,
                                      const QString &skinId)
{
    if (!isKnownCategory(categoryId))
        return false;
    if (!skinId.isEmpty() && !SkinCatalogue::ids().contains(skinId))
        return false;
    m_overrides.insert(categoryId, skinId);
    if (m_root.isEmpty())
        return true;

    QJsonObject categories;
    for (const Row &row : table()) {
        const auto it = m_overrides.constFind(row.id);
        if (it == m_overrides.cend() || it.value() == row.defaultSkinId)
            continue;
        categories.insert(row.id, it.value());
    }
    QJsonObject body;
    body.insert(QStringLiteral("version"), kVersion);
    body.insert(QStringLiteral("categories"), categories);
    return JsonFileStore::write(filePath(), body);
}

void SkinCategoryMap::reset()
{
    m_overrides.clear();
    if (m_root.isEmpty())
        return;

    QJsonObject categories;
    QJsonObject body;
    body.insert(QStringLiteral("version"), kVersion);
    body.insert(QStringLiteral("categories"), categories);
    JsonFileStore::write(filePath(), body);
}

QString SkinCategoryMap::resolve(Light light, Time time, Place place,
                                 bool leaveByOpen) const
{
    // §2.7 rule 5: the leave-by row applies at once, on the open screen and
    // Sun alone, whatever Time and Place are, ahead of every other row —
    // including a row the user has overridden.
    if (leaveByOpen && light == Light::Sun) {
        for (const Row &row : table()) {
            if (row.leaveByScreen)
                return skinFor(row.id);
        }
    }

    for (const Row &row : table()) {
        if (row.leaveByScreen)
            continue;
        if (row.light != light)
            continue;
        if (!row.times.isEmpty() && !row.times.contains(time))
            continue;
        if (row.place && *row.place != place)
            continue;
        return skinFor(row.id);
    }
    return QString();
}

void SkinCategoryMap::load()
{
    if (m_root.isEmpty())
        return;

    QJsonObject body;
    if (!JsonFileStore::read(filePath(), &body))
        return;
    if (body.value(QStringLiteral("version")).toInt() != kVersion)
        return;

    const QJsonObject categories = body.value(QStringLiteral("categories")).toObject();
    const QStringList catalogue = SkinCatalogue::ids();
    for (const QString &categoryId : categories.keys()) {
        if (!isKnownCategory(categoryId))
            continue;
        const QString skinId = categories.value(categoryId).toString();
        if (skinId.isEmpty() || !catalogue.contains(skinId))
            continue;
        m_overrides.insert(categoryId, skinId);
    }
}
