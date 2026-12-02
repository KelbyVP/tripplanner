#include "SegmentCatalogStore.h"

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
