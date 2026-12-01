#include "DayEventStore.h"

#include "JsonFileStore.h"

#include <algorithm>

#include <QJsonArray>
#include "AppPaths.h"
#include <QTime>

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

DayEventStore::DayEventStore(QObject *parent)
    : QObject(parent)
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

void DayEventStore::saveEvent(const DayEventEntry &event)
{
    if (event.id.isEmpty() || !event.date.isValid() || event.name.trimmed().isEmpty())
        return;
    // TP-16: refuse any scope other than trip Scope A.
    if (event.scope != QLatin1String("Trip"))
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
    save();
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
    save();
    emit eventsChanged();
}

void DayEventStore::clear()
{
    m_events.clear();
    save();
    emit eventsChanged();
}

void DayEventStore::load()
{
    m_events.clear();
    QJsonObject body;
    if (!JsonFileStore::read(storagePath(), &body))
        return;
    const QJsonArray arr = body.value(QStringLiteral("events")).toArray();
    for (const QJsonValue &v : arr) {
        const DayEventEntry e = DayEventEntry::fromJson(v.toObject());
        if (!e.id.isEmpty() && e.date.isValid() && e.scope == QLatin1String("Trip"))
            m_events.append(e);
    }
}

void DayEventStore::save() const
{
    QJsonArray arr;
    for (const DayEventEntry &e : m_events)
        arr.append(e.toJson());
    QJsonObject body;
    body.insert(QStringLiteral("events"), arr);
    JsonFileStore::write(storagePath(), body);
}

QString DayEventStore::defaultStoragePath() const
{
    return AppPaths::appData() + QStringLiteral("/day_events.json");
}
