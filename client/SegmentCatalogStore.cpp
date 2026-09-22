#include "SegmentCatalogStore.h"

#include "JsonFileStore.h"

#include <algorithm>

#include <QJsonArray>
#include <QStandardPaths>

QJsonObject SegmentCatalogEntry::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("tripId"), tripId);
    o.insert(QStringLiteral("kind"), kind);
    o.insert(QStringLiteral("operator"), operatorName);
    if (start.isValid())
        o.insert(QStringLiteral("start"), start.toString(Qt::ISODate));
    if (end.isValid())
        o.insert(QStringLiteral("end"), end.toString(Qt::ISODate));
    return o;
}

SegmentCatalogEntry SegmentCatalogEntry::fromJson(const QJsonObject &obj)
{
    SegmentCatalogEntry e;
    e.id = obj.value(QStringLiteral("id")).toString();
    e.tripId = obj.value(QStringLiteral("tripId")).toString();
    e.kind = obj.value(QStringLiteral("kind")).toString();
    e.operatorName = obj.value(QStringLiteral("operator")).toString();
    e.start = QDate::fromString(obj.value(QStringLiteral("start")).toString(), Qt::ISODate);
    e.end = QDate::fromString(obj.value(QStringLiteral("end")).toString(), Qt::ISODate);
    return e;
}

SegmentCatalogStore::SegmentCatalogStore(QObject *parent)
    : QObject(parent)
{
    load();
}

void SegmentCatalogStore::setStoragePath(const QString &path)
{
    if (m_storagePath == path)
        return;
    m_storagePath = path;
    load();
}

QString SegmentCatalogStore::storagePath() const
{
    return m_storagePath.isEmpty() ? defaultStoragePath() : m_storagePath;
}

QVector<SegmentCatalogEntry> SegmentCatalogStore::forTrip(const QString &tripId) const
{
    QVector<SegmentCatalogEntry> out;
    for (const SegmentCatalogEntry &s : m_segments) {
        if (s.tripId == tripId)
            out.append(s);
    }
    return out;
}

void SegmentCatalogStore::saveSegment(const SegmentCatalogEntry &seg)
{
    if (seg.id.isEmpty() || seg.tripId.isEmpty() || seg.kind.isEmpty())
        return;
    bool found = false;
    for (int i = 0; i < m_segments.size(); ++i) {
        if (m_segments.at(i).id == seg.id) {
            m_segments[i] = seg;
            found = true;
            break;
        }
    }
    if (!found)
        m_segments.append(seg);
    save();
    emit segmentsChanged();
}

void SegmentCatalogStore::removeSegment(const QString &id)
{
    const auto before = m_segments.size();
    m_segments.erase(std::remove_if(m_segments.begin(), m_segments.end(),
                                     [&](const SegmentCatalogEntry &s) { return s.id == id; }),
                     m_segments.end());
    if (m_segments.size() == before)
        return;
    save();
    emit segmentsChanged();
}

void SegmentCatalogStore::clear()
{
    m_segments.clear();
    save();
    emit segmentsChanged();
}

void SegmentCatalogStore::load()
{
    m_segments.clear();
    QJsonObject body;
    if (!JsonFileStore::read(storagePath(), &body))
        return;
    const QJsonArray arr = body.value(QStringLiteral("segments")).toArray();
    for (const QJsonValue &v : arr) {
        const SegmentCatalogEntry e = SegmentCatalogEntry::fromJson(v.toObject());
        if (!e.id.isEmpty() && !e.tripId.isEmpty())
            m_segments.append(e);
    }
}

void SegmentCatalogStore::save() const
{
    QJsonArray arr;
    for (const SegmentCatalogEntry &s : m_segments)
        arr.append(s.toJson());
    QJsonObject body;
    body.insert(QStringLiteral("segments"), arr);
    JsonFileStore::write(storagePath(), body);
}

QString SegmentCatalogStore::defaultStoragePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/segment_catalog.json");
}
