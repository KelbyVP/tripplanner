#include "ExpenseCodec.h"

#include <QJsonArray>
#include <QJsonValue>

namespace ExpenseCodec {

QStringList cleanParticipantList(const QStringList &raw)
{
    QStringList cleaned;
    cleaned.reserve(raw.size());
    for (const QString &item : raw) {
        const QString trimmed = item.trimmed();
        if (!trimmed.isEmpty() && !cleaned.contains(trimmed))
            cleaned.append(trimmed);
    }
    return cleaned;
}

QJsonObject encode(const ExpenseEntry &entry)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), entry.id);
    o.insert(QStringLiteral("tripId"), entry.tripId);
    if (entry.date.isValid())
        o.insert(QStringLiteral("date"), entry.date.toString(Qt::ISODate));
    o.insert(QStringLiteral("amount"), entry.amount);
    o.insert(QStringLiteral("currency"), entry.currency);
    o.insert(QStringLiteral("note"), entry.note);
    o.insert(QStringLiteral("splitRule"), entry.splitRule);

    const QString cleanCategory = entry.category.trimmed().toLower();
    if (!cleanCategory.isEmpty())
        o.insert(QStringLiteral("category"), cleanCategory);

    const QString cleanPaidBy = entry.paidBy.trimmed();
    if (!cleanPaidBy.isEmpty())
        o.insert(QStringLiteral("paidBy"), cleanPaidBy);

    const QStringList cleanMembers = cleanParticipantList(entry.participants);
    if (!cleanMembers.isEmpty())
        o.insert(QStringLiteral("participants"), QJsonArray::fromStringList(cleanMembers));

    if (entry.isCash)
        o.insert(QStringLiteral("isCash"), true);

    const QString cleanReceipt = entry.receiptPath.trimmed();
    if (!cleanReceipt.isEmpty())
        o.insert(QStringLiteral("receiptPath"), cleanReceipt);

    return o;
}

ExpenseEntry decode(const QJsonObject &obj)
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
    e.category = obj.value(QStringLiteral("category")).toString().trimmed().toLower();
    e.paidBy = obj.value(QStringLiteral("paidBy")).toString().trimmed();

    QStringList rawMembers;
    const QJsonArray memberArr = obj.value(QStringLiteral("participants")).toArray();
    for (const QJsonValue &val : memberArr)
        rawMembers.append(val.toString());
    e.participants = cleanParticipantList(rawMembers);

    e.isCash = obj.value(QStringLiteral("isCash")).toBool(false);
    e.receiptPath = obj.value(QStringLiteral("receiptPath")).toString().trimmed();
    return e;
}

} // namespace ExpenseCodec

QJsonObject ExpenseEntry::toJson() const
{
    return ExpenseCodec::encode(*this);
}

ExpenseEntry ExpenseEntry::fromJson(const QJsonObject &obj)
{
    return ExpenseCodec::decode(obj);
}
