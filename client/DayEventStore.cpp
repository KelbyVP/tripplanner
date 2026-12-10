#include "DayEventStore.h"

#include "AppPaths.h"

#include <QTime>

#include <algorithm>

namespace {

void splitTime(const QString &start, QString *clock, QString *meridiem, QString *display)
{
    const QTime t = QTime::fromString(start.trimmed(), QStringLiteral("HH:mm"));
    if (!t.isValid()) {
        *clock = start;
        *meridiem = QString();
        *display = start;
        return;
    }
    *display = t.toString(QStringLiteral("h:mm AP"));
    const QStringList parts = display->split(QLatin1Char(' '));
    *clock = parts.value(0);
    *meridiem = parts.value(1);
}

} // namespace

Occasion DayEventEntry::toOccasion() const
{
    Occasion o;
    o.id = id;
    o.name = name;
    o.note = note;
    o.detail = detail.isEmpty() ? note : detail;
    o.kind = kind;
    o.start = start;
    o.end = QString();
    o.critical = false;
    o.dayId = date.toString(Qt::ISODate);
    QString clock;
    QString meridiem;
    QString display;
    splitTime(start, &clock, &meridiem, &display);
    o.time = display;
    o.clock = clock;
    o.meridiem = meridiem;
    o.eyebrow = scope; // paints Scope A as "Trip"
    return o;
}

DayEventStore *DayEventStore::defaultStore()
{
    static DayEventStore store;
    return &store;
}

DayEventStore::DayEventStore(QObject *parent)
    : QObject(parent)
    , m_backend(QStringLiteral("events"), QStringLiteral("events"))
{
    load();
}

void DayEventStore::setStoragePath(const QString &path)
{
    if (m_storagePath == path)
        return;
    m_storagePath = path;
    load();
}

QString DayEventStore::storagePath() const
{
    return m_storagePath.isEmpty() ? defaultStoragePath() : m_storagePath;
}

QString DayEventStore::databasePath() const
{
    return m_backend.databasePath();
}

void DayEventStore::setScopeId(const QString &scopeId)
{
    const QString normalized = ScopedCatalogStore::normalizeScopeId(scopeId);
    if (m_scopeId == normalized)
        return;
    m_scopeId = normalized;
    load();
    emit eventsChanged();
}

QVector<DayEventEntry> DayEventStore::forDate(const QDate &date, const QString &tripId) const
{
    QVector<DayEventEntry> out;
    for (const DayEventEntry &e : m_events) {
        if (e.date != date)
            continue;
        if (!tripId.isEmpty() && e.tripId != tripId)
            continue;
        out.append(e);
    }
    std::sort(out.begin(), out.end(), [](const DayEventEntry &a, const DayEventEntry &b) {
        return a.start < b.start;
    });
    return out;
}

void DayEventStore::saveEvent(const DayEventEntry &event, CatalogWriteOrigin origin,
                              const QString &remoteUpdated)
{
    if (event.id.isEmpty() || !event.date.isValid() || event.name.trimmed().isEmpty())
        return;
    // TP-16: refuse any scope other than trip Scope A.
    if (event.scope != QLatin1String("Trip"))
        return;

    m_backend.configure(storagePath(), m_scopeId);
    CatalogSyncMarks marks(m_backend);
    if (origin == CatalogWriteOrigin::Remote && marks.tombstoned(event.id))
        return;

    bool found = false;
    for (int i = 0; i < m_events.size(); ++i) {
        if (m_events.at(i).id == event.id) {
            m_events[i] = event;
            found = true;
            break;
        }
    }
    if (!found)
        m_events.append(event);

    m_backend.upsert(event.id, event.toJson());
    if (origin == CatalogWriteOrigin::Remote)
        marks.noteRemote(event.id, remoteUpdated);
    else
        marks.noteLocal(event.id);
    emit eventsChanged();
}

void DayEventStore::removeEvent(const QString &id)
{
    const auto before = m_events.size();
    m_events.erase(std::remove_if(m_events.begin(), m_events.end(),
                                  [&](const DayEventEntry &e) { return e.id == id; }),
                   m_events.end());
    if (m_events.size() == before)
        return;

    m_backend.configure(storagePath(), m_scopeId);
    m_backend.remove(id);
    CatalogSyncMarks(m_backend).noteTombstone(id);
    emit eventsChanged();
}

void DayEventStore::clear()
{
    m_events.clear();
    m_backend.configure(storagePath(), m_scopeId);
    m_backend.clearScope();
    CatalogSyncMarks(m_backend).clear();
    emit eventsChanged();
}

void DayEventStore::load()
{
    m_events.clear();
    m_backend.configure(storagePath(), m_scopeId);
    const QVector<QJsonObject> rows = m_backend.loadAll();
    for (const QJsonObject &obj : rows) {
        const DayEventEntry e = DayEventEntry::fromJson(obj);
        if (!e.id.isEmpty() && e.date.isValid() && e.scope == QLatin1String("Trip"))
            m_events.append(e);
    }

    QStringList ids;
    ids.reserve(m_events.size());
    for (const DayEventEntry &e : m_events)
        ids.append(e.id);
    CatalogSyncMarks(m_backend).migrateLegacyRows(ids);
}

CatalogSyncMarks DayEventStore::syncMarks() const
{
    m_backend.configure(storagePath(), m_scopeId);
    return CatalogSyncMarks(m_backend);
}

QString DayEventStore::defaultStoragePath() const
{
    return AppPaths::appData() + QStringLiteral("/day_events.sqlite");
}
