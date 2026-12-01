#include "TripCatalogStore.h"

QJsonObject TripCatalogEntry::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("kind"), kind);
    if (start.isValid())
        o.insert(QStringLiteral("start"), start.toString(Qt::ISODate));
    if (end.isValid())
        o.insert(QStringLiteral("end"), end.toString(Qt::ISODate));
    if (!fixtureKey.isEmpty())
        o.insert(QStringLiteral("fixtureKey"), fixtureKey);
    return o;
}

TripCatalogEntry TripCatalogEntry::fromJson(const QJsonObject &obj)
{
    TripCatalogEntry e;
    e.id = obj.value(QStringLiteral("id")).toString();
    e.name = obj.value(QStringLiteral("name")).toString();
    e.kind = obj.value(QStringLiteral("kind")).toString();
    e.start = QDate::fromString(obj.value(QStringLiteral("start")).toString(), Qt::ISODate);
    e.end = QDate::fromString(obj.value(QStringLiteral("end")).toString(), Qt::ISODate);
    e.fixtureKey = obj.value(QStringLiteral("fixtureKey")).toString();
    return e;
}
