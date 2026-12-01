#include "OccasionDescriptor.h"

#include "ArtworkEnsure.h"
#include "store/DeviceSchema.h"
#include "store/DeviceStore.h"
#include "OccasionMapper.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonValue>
#include <QUrlQuery>

// Brief 11 K2 and K16. Every occasion-specific fact is a value here: the one
// endpoint shape, the pure mapper, and the interim store. AssetChannel runs
// them and learns nothing about diaries or dress codes.

namespace {

/// K16. Bumping this retires every stored day at once, because a file written
/// by another mapper is read as a miss rather than remapped on a guess.
const int kMapperVersion = 1;

const QLatin1StringView kVersionKey("mapper_version");
const QLatin1StringView kDayIdKey("day_id");
const QLatin1StringView kItemsKey("items");
const QLatin1StringView kDateKey("date");

/// K8 / the Brief 11 security table. The day id is quoted with the same
/// escaper the caption filter uses, so a `"` inside an id cannot break the
/// filter into a second clause.
QUrl occasionListUrl(const QUrl &base, const QString &dayId)
{
    QUrl url(base);
    url.setPath(QStringLiteral("/api/collections/occasions/records"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(dayId));
    // Escape's fattest port day is six rows, but the default page size is 30
    // and a dropped row is a missed excursion.
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    url.setQuery(query);
    return url;
}

/// TDD step 3.5. This store used to be one JSON file with a layout only this
/// file knew, written with QIODevice::Truncate - so a process killed mid-write
/// left a truncated file and every remembered day went with it, which is the
/// defect Brief 13 finding F2 took out of the day-identity store while this one
/// kept it. It is one record per date in the shared store now: the write is
/// tmp-then-rename, and one bad day cannot take the others with it.
bool occasionCacheRead(const QString &root, const QString &dateKey, const QString &dayId,
                       QJsonArray *out)
{
    if (root.isEmpty() || dateKey.isEmpty() || !out)
        return false; // an unset root is a miss, never the working directory
    DeviceStore store(root);
    const kvp::Result<QJsonObject> stored =
        store.records().get(DeviceSchema::occasionDays(), dateKey);
    if (!stored.ok())
        return false;
    const QJsonValue entry = stored.value();
    if (entry.toObject().value(kVersionKey).toInt() != kMapperVersion)
        return false;
    // The day id the entry was written against has to be the day being asked
    // for. A date alone is not the key: an entry can only have been filed under
    // this date for another day by a bug - a reply that outlived the day flip
    // that issued it - and serving it would paint one day's rows under another
    // for as long as the file survives, restarts included.
    if (entry.toObject().value(kDayIdKey).toString() != dayId)
        return false;
    const QJsonValue items = entry.toObject().value(kItemsKey);
    if (!items.isArray())
        return false;
    // An empty array is a HIT: the day is known to carry no rows (K4 case 2),
    // and the diary must stay empty rather than refill from the fixture.
    *out = items.toArray();
    return true;
}

bool occasionCacheWrite(const QString &root, const QString &dateKey,
                        const QString &dayId, const QJsonArray &items)
{
    if (root.isEmpty() || dateKey.isEmpty())
        return false;
    QJsonObject entry;
    entry.insert(kDateKey, dateKey);
    entry.insert(kDayIdKey, dayId);
    // K16. Every record carries the version that wrote it, where the file used
    // to carry one for the whole store. Bumping it still retires every stored
    // day at once - each record's stamp now fails to match instead of one - and
    // a half-written store can no longer retire the days it did not touch.
    entry.insert(kVersionKey, kMapperVersion);
    entry.insert(kItemsKey, items); // raw server rows, never the mapped prose
    DeviceStore store(root);
    return store.records().upsert(DeviceSchema::occasionDays(), entry).ok();
}

} // namespace

const AssetDescriptor kOccasionDescriptor{
    QLatin1StringView("occasions"),
    QLatin1StringView("occasions"),
    true,  // K1: list only. No create, no worker, no enqueue.
    false,
    nullptr,
    nullptr,
    nullptr,
    {nullptr, nullptr},
    kDefaultOccasionRefreshMs, // K24: the repository owns the timer; this is its interval.
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {
        occasionListUrl,
        &OccasionMapper::mapOccasionItems,
        occasionCacheRead,
        occasionCacheWrite,
    },
};
