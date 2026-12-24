#include "PackItemStore.h"

QJsonObject CustomPackItem::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("tripId"), tripId);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("category"), category);
    o.insert(QStringLiteral("packed"), packed);
    o.insert(QStringLiteral("locked"), locked);
    o.insert(QStringLiteral("generated"), generated);
    o.insert(QStringLiteral("weightKg"), weightKg);
    o.insert(QStringLiteral("reason"), reason);
    o.insert(QStringLiteral("coverCount"), coverCount);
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
    item.locked = obj.value(QStringLiteral("locked")).toBool(false);
    item.generated = obj.value(QStringLiteral("generated")).toBool(false);
    item.weightKg = obj.value(QStringLiteral("weightKg")).toDouble(0.0);
    item.reason = obj.value(QStringLiteral("reason")).toString();
    item.coverCount = obj.value(QStringLiteral("coverCount")).toInt(1);
    return item;
}
