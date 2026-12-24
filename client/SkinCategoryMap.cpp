#include "SkinCategoryMap.h"

#include "SkinCatalogue.h"

#include <QJsonObject>

namespace {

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
    : m_store(storeRoot)
{
    load();
}

void SkinCategoryMap::setStoreRoot(const QString &storeRoot)
{
    m_store.setStoreRoot(storeRoot);
    load();
}

QString SkinCategoryMap::filePath() const
{
    return m_store.filePath();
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

bool SkinCategoryMap::writeOverrides() const
{
    QJsonObject categories;
    for (const Row &row : table()) {
        const auto it = m_overrides.constFind(row.id);
        if (it == m_overrides.cend() || it.value() == row.defaultSkinId)
            continue;
        categories.insert(row.id, it.value());
    }
    return m_store.save(categories);
}

bool SkinCategoryMap::setCategorySkin(const QString &categoryId,
                                      const QString &skinId)
{
    if (!isKnownCategory(categoryId))
        return false;
    if (!skinId.isEmpty() && !SkinCatalogue::ids().contains(skinId))
        return false;
    m_overrides.insert(categoryId, skinId);
    return writeOverrides();
}

void SkinCategoryMap::reset()
{
    m_overrides.clear();
    writeOverrides();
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

SkinCategoryMap::AutoProposal SkinCategoryMap::evaluateAutoProposal(
    Light light, Time time, Place place, bool leaveByOpen, bool autoProposalsEnabled) const
{
    AutoProposal out;
    if (leaveByOpen && light == Light::Sun) {
        for (const Row &row : table()) {
            if (row.leaveByScreen) {
                out.skinId = skinFor(row.id);
                out.categoryId = row.id;
                out.applyImmediately = !out.skinId.isEmpty();
                return out;
            }
        }
    }
    if (!autoProposalsEnabled)
        return out;

    for (const Row &row : table()) {
        if (row.leaveByScreen)
            continue;
        if (row.light != light)
            continue;
        if (!row.times.isEmpty() && !row.times.contains(time))
            continue;
        if (row.place && *row.place != place)
            continue;
        out.skinId = skinFor(row.id);
        out.categoryId = row.id;
        return out;
    }
    return out;
}

void SkinCategoryMap::load()
{
    m_overrides.clear();
    const QStringList catalogue = SkinCatalogue::ids();
    const QHash<QString, QString> loaded = m_store.load();
    for (auto it = loaded.cbegin(); it != loaded.cend(); ++it) {
        if (!isKnownCategory(it.key()))
            continue;
        const QString skinId = it.value();
        if (skinId.isEmpty() || !catalogue.contains(skinId))
            continue;
        m_overrides.insert(it.key(), skinId);
    }
}
