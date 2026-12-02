#include "conflict/ContestedSheetModel.h"
#include "sync/WriteProject.h"

ContestedSheetModel::ContestedSheetModel(QObject *parent)
    : QObject(parent)
{
}

ContestedSheetModel::ContestedSheetModel(WriteQueue &queue, QObject *parent)
    : QObject(parent)
    , m_queue(&queue)
{
}

void ContestedSheetModel::setWriteQueue(WriteQueue *queue)
{
    m_queue = queue;
}

void ContestedSheetModel::load(const QString &collection, const QJsonObject &row,
                               const QJsonArray &conflicts)
{
    m_collection = collection;
    m_row = row;
    m_conflicts = conflicts;
    emit contestedFieldsChanged();
}

QStringList ContestedSheetModel::contestedFields() const
{
    QStringList out;
    const QJsonValue value = m_row.value(QStringLiteral("contested_fields"));
    if (value.isArray()) {
        for (const QJsonValue &item : value.toArray())
            out.append(item.toString());
    }
    return out;
}

QVariantList ContestedSheetModel::versions(const QString &field) const
{
    QVariantList out;
    const QString entityRef = m_collection + QLatin1Char('/') + m_row.value(QStringLiteral("id")).toString();
    for (const QJsonValue &conflict : m_conflicts) {
        const QJsonObject obj = conflict.toObject();
        if (obj.value(QStringLiteral("entity_ref")).toString() != entityRef)
            continue;
        if (!obj.value(QStringLiteral("field")).toString().isEmpty()
            && obj.value(QStringLiteral("field")).toString() != field)
            continue;
        if (!obj.value(QStringLiteral("resolution")).toString().isEmpty())
            continue;
        const QJsonValue versionsValue = obj.value(QStringLiteral("versions"));
        if (!versionsValue.isArray())
            continue;
        for (const QJsonValue &version : versionsValue.toArray()) {
            const QJsonObject v = version.toObject();
            if (v.value(QStringLiteral("field")).toString() != field)
                continue;
            QVariantMap entry;
            entry.insert(QStringLiteral("field"), v.value(QStringLiteral("field")).toString());
            entry.insert(QStringLiteral("by"), v.value(QStringLiteral("by")).toString());
            entry.insert(QStringLiteral("at"), v.value(QStringLiteral("at")).toString());
            entry.insert(QStringLiteral("value"), v.value(QStringLiteral("value")).toVariant());
            out.append(entry);
        }
    }
    return out;
}

bool ContestedSheetModel::propose(const QString &field, const QVariant &value)
{
    return propose(field, QJsonValue::fromVariant(value));
}

bool ContestedSheetModel::propose(const QString &field, const QJsonValue &value)
{
    m_refusal.clear();
    if (!m_queue) {
        m_refusal = QStringLiteral("no write queue, so a proposal cannot be sent");
        emit lastRefusalChanged();
        return false;
    }
    if (!contestedFields().contains(field)) {
        m_refusal = QStringLiteral("%1 is not contested on this row").arg(field);
        emit lastRefusalChanged();
        return false;
    }
    const FieldWrite write = WriteProject::writeFor(m_collection, m_row, field, value);
    const QString id = m_queue->enqueue(write);
    if (id.isEmpty()) {
        m_refusal = m_queue->lastRefusal();
        emit lastRefusalChanged();
        return false;
    }
    emit lastRefusalChanged();
    return true;
}

QString ContestedSheetModel::lastRefusal() const
{
    return m_refusal;
}
