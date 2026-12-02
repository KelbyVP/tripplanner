#include "DayEventStore.h"

QJsonObject DayEventEntry::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("tripId"), tripId);
    o.insert(QStringLiteral("date"), date.toString(Qt::ISODate));
    o.insert(QStringLiteral("start"), start);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("note"), note);
    o.insert(QStringLiteral("detail"), detail);
    o.insert(QStringLiteral("scope"), scope);
    o.insert(QStringLiteral("kind"), kind);
    return o;
}

DayEventEntry DayEventEntry::fromJson(const QJsonObject &obj)
{
    DayEventEntry e;
    e.id = obj.value(QStringLiteral("id")).toString();
    e.tripId = obj.value(QStringLiteral("tripId")).toString();
    e.date = QDate::fromString(obj.value(QStringLiteral("date")).toString(), Qt::ISODate);
    e.start = obj.value(QStringLiteral("start")).toString();
    e.name = obj.value(QStringLiteral("name")).toString();
    e.note = obj.value(QStringLiteral("note")).toString();
    e.detail = obj.value(QStringLiteral("detail")).toString();
    e.scope = obj.value(QStringLiteral("scope")).toString(QStringLiteral("Trip"));
    e.kind = obj.value(QStringLiteral("kind")).toString(QStringLiteral("other"));
    return e;
}
