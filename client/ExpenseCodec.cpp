#include "ExpenseStore.h"

QJsonObject ExpenseEntry::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("tripId"), tripId);
    if (date.isValid())
        o.insert(QStringLiteral("date"), date.toString(Qt::ISODate));
    o.insert(QStringLiteral("amount"), amount);
    o.insert(QStringLiteral("currency"), currency);
    o.insert(QStringLiteral("note"), note);
    o.insert(QStringLiteral("splitRule"), splitRule);
    return o;
}

ExpenseEntry ExpenseEntry::fromJson(const QJsonObject &obj)
{
    ExpenseEntry e;
    e.id = obj.value(QStringLiteral("id")).toString();
    e.tripId = obj.value(QStringLiteral("tripId")).toString();
    const QString rawDate = obj.value(QStringLiteral("date")).toString();
    if (!rawDate.isEmpty())
        e.date = QDate::fromString(rawDate.left(10), Qt::ISODate);
    e.amount = obj.value(QStringLiteral("amount")).toDouble();
    e.currency = obj.value(QStringLiteral("currency")).toString(QStringLiteral("EUR")).trimmed().toUpper();
    e.note = obj.value(QStringLiteral("note")).toString();
    e.splitRule = obj.value(QStringLiteral("splitRule")).toString();
    return e;
}
