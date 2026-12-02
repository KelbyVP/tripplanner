#include "SegmentCatalogStore.h"

#include "JsonFileStore.h"

#include <algorithm>

#include <QJsonArray>
#include "AppPaths.h"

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
    return AppPaths::appData() + QStringLiteral("/segment_catalog.json");
}
