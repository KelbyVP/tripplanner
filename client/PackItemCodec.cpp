#include "PackItemStore.h"

QJsonObject CustomPackItem::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("tripId"), tripId);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("category"), category);
    o.insert(QStringLiteral("packed"), packed);
    return o;
}

CustomPackItem CustomPackItem::fromJson(const QJsonObject &obj)
{
    CustomPackItem item;
    item.id = obj.value(QStringLiteral("id")).toString();
    item.tripId = obj.value(QStringLiteral("tripId")).toString();
    item.name = obj.value(QStringLiteral("name")).toString();
    item.category = obj.value(QStringLiteral("category")).toString(QStringLiteral("essential"));
    item.packed = obj.value(QStringLiteral("packed")).toBool(false);
    return item;
}
