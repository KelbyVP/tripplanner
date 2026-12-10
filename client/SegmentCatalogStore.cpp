#include "SegmentCatalogStore.h"

#include "AppPaths.h"

#include <algorithm>

SegmentCatalogStore::SegmentCatalogStore(QObject *parent)
    : QObject(parent)
    , m_backend(QStringLiteral("segments"), QStringLiteral("segments"))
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

QString SegmentCatalogStore::databasePath() const
{
    return m_backend.databasePath();
}

void SegmentCatalogStore::setScopeId(const QString &scopeId)
{
    const QString normalized = ScopedCatalogStore::normalizeScopeId(scopeId);
    if (m_scopeId == normalized)
        return;
    m_scopeId = normalized;
    load();
    emit segmentsChanged();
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

void SegmentCatalogStore::saveSegment(const SegmentCatalogEntry &seg, CatalogWriteOrigin origin,
                                      const QString &remoteUpdated)
{
    if (seg.id.isEmpty() || seg.tripId.isEmpty() || seg.kind.isEmpty())
        return;

    m_backend.configure(storagePath(), m_scopeId);
    CatalogSyncMarks marks(m_backend);
    if (origin == CatalogWriteOrigin::Remote && marks.tombstoned(seg.id))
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

    m_backend.upsert(seg.id, seg.toJson());
    if (origin == CatalogWriteOrigin::Remote)
        marks.noteRemote(seg.id, remoteUpdated);
    else
        marks.noteLocal(seg.id);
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

    m_backend.configure(storagePath(), m_scopeId);
    m_backend.remove(id);
    CatalogSyncMarks(m_backend).noteTombstone(id);
    emit segmentsChanged();
}

void SegmentCatalogStore::clear()
{
    m_segments.clear();
    m_backend.configure(storagePath(), m_scopeId);
    m_backend.clearScope();
    CatalogSyncMarks(m_backend).clear();
    emit segmentsChanged();
}

void SegmentCatalogStore::load()
{
    m_segments.clear();
    m_backend.configure(storagePath(), m_scopeId);
    const QVector<QJsonObject> rows = m_backend.loadAll();
    for (const QJsonObject &obj : rows) {
        const SegmentCatalogEntry e = SegmentCatalogEntry::fromJson(obj);
        if (!e.id.isEmpty() && !e.tripId.isEmpty())
            m_segments.append(e);
    }

    QStringList ids;
    ids.reserve(m_segments.size());
    for (const SegmentCatalogEntry &e : m_segments)
        ids.append(e.id);
    CatalogSyncMarks(m_backend).migrateLegacyRows(ids);
}

CatalogSyncMarks SegmentCatalogStore::syncMarks() const
{
    m_backend.configure(storagePath(), m_scopeId);
    return CatalogSyncMarks(m_backend);
}

QString SegmentCatalogStore::defaultStoragePath() const
{
    return AppPaths::appData() + QStringLiteral("/segment_catalog.sqlite");
}
