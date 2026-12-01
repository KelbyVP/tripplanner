#include "DayIdentityCache.h"

#include "DayIdentityProject.h"
#include "DayIdentityRecord.h"
#include "store/DeviceSchema.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

namespace {

/// The one record in the calendar collection. The name the file used to
/// carry, kept: it is what a person reading the store sees, and there has
/// never been a second calendar on a device.
const QString kRowId = QStringLiteral("last-good");

} // namespace

DayIdentityCache::DayIdentityCache(const QString &root)
    : m_store(root)
{
}

QString DayIdentityCache::filePath() const
{
    return m_store.pathFor(DeviceSchema::tripCalendar());
}

bool DayIdentityCache::write(const DayIdentitySnapshot &snapshot)
{
    if (snapshot.days.isEmpty())
        return false; // never persist an empty calendar over a good one

    const QJsonObject record = DayIdentityRecord::toJson(snapshot);

    // Brief 13 F2, then TDD step 3.5. This used to open its own file with
    // QIODevice::Truncate, so a process killed mid-write left a truncated file
    // that read() then missed - and "last-good must never blank a painted
    // line" failed at exactly the moment it matters. The write is the shared
    // store's now: one declaration, one atomic commit, and a record the store
    // refuses is a record that changed nothing on disk.
    return m_store.records().upsert(DeviceSchema::tripCalendar(), record).ok();
}

bool DayIdentityCache::read(DayIdentitySnapshot *out) const
{
    if (!out)
        return false;

    const kvp::Result<QJsonObject> stored =
        m_store.records().get(DeviceSchema::tripCalendar(), kRowId);
    if (!stored.ok())
        return false;
    const QJsonObject record = stored.value();

    const QJsonValue daysValue = record.value(QStringLiteral("days"));
    if (!daysValue.isArray())
        return false;
    const QJsonArray days = daysValue.toArray();
    if (days.isEmpty())
        return false;

    // Projection re-runs, so portTitle and dayNumber come back without ever
    // having been on disk (K26).
    // A Brief 10 file, or one written before K-12, carries no `segments` key.
    // toArray() answers empty for it, which is exactly right: no segment covers
    // any day, so every row names no vehicle until the next successful refresh.
    const DayIdentitySnapshot projected = DayIdentityProject::projectSnapshot(
        record.value(QStringLiteral("trip")).toObject(), days,
        record.value(QStringLiteral("segments")).toArray(),
        DayIdentityProject::parsePbDate(record.value(QStringLiteral("live_date")).toString()));
    if (projected.days.isEmpty())
        return false; // every stored row was unusable: a miss, not a blank day

    *out = projected;
    return true;
}
