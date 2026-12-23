#include "conflict/ContestedSheetModel.h"
#include "sync/WriteProject.h"

#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QTimeZone>

namespace {

ContestedSheetModel *g_installed = nullptr;

} // namespace

void ContestedSheetModel::install(ContestedSheetModel *model)
{
    g_installed = model;
}

ContestedSheetModel *ContestedSheetModel::installed()
{
    return g_installed;
}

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
    m_entities.clear();
    m_currentIndex = 0;
    if (!collection.isEmpty() && !contestedFields().isEmpty()) {
        m_entities.append(ContestedEntity{collection, row});
        m_sheetVisible = true;
    } else {
        m_sheetVisible = false;
    }
    emit contestedFieldsChanged();
    emit hasContestChanged();
    emit queueChanged();
    emit sheetVisibleChanged();
}

bool ContestedSheetModel::hasContest() const
{
    return !contestedFields().isEmpty();
}

QString ContestedSheetModel::activeEntityRef() const
{
    if (m_collection.isEmpty())
        return {};
    return m_collection + QLatin1Char('/') + m_row.value(QStringLiteral("id")).toString();
}

QString ContestedSheetModel::currentEntityLabel() const
{
    const QString title = m_row.value(QStringLiteral("title")).toString().trimmed();
    if (!title.isEmpty())
        return m_collection + QStringLiteral(" · ") + title;
    return activeEntityRef();
}

QString ContestedSheetModel::queuePositionLine() const
{
    if (m_entities.isEmpty())
        return {};
    return QStringLiteral("%1 of %2").arg(m_currentIndex + 1).arg(m_entities.size());
}

void ContestedSheetModel::applyCurrentEntity()
{
    if (m_entities.isEmpty() || m_currentIndex < 0 || m_currentIndex >= m_entities.size()) {
        m_collection.clear();
        m_row = QJsonObject();
    } else {
        m_collection = m_entities.at(m_currentIndex).collection;
        m_row = m_entities.at(m_currentIndex).row;
    }
    emit contestedFieldsChanged();
    emit hasContestChanged();
    emit queueChanged();
    emit repliesChanged();
}

void ContestedSheetModel::takePull(const QJsonArray &collections)
{
    QJsonArray conflicts;
    QHash<QString, QJsonObject> rowsByRef;
    for (const QJsonValue &lineValue : collections) {
        const QJsonObject line = lineValue.toObject();
        const QString name = line.value(QStringLiteral("collection")).toString();
        const QJsonArray rows = line.value(QStringLiteral("rows")).toArray();
        if (name == QLatin1String("conflicts")) {
            for (const QJsonValue &rowValue : rows) {
                const QJsonObject wire = rowValue.toObject();
                QJsonObject conflict = wire.value(QStringLiteral("values")).toObject();
                if (!conflict.value(QStringLiteral("resolution")).toString().trimmed().isEmpty())
                    continue;
                conflict.insert(QStringLiteral("id"), wire.value(QStringLiteral("uuid")).toString());
                conflicts.append(conflict);
            }
            continue;
        }
        for (const QJsonValue &rowValue : rows) {
            const QJsonObject wire = rowValue.toObject();
            QJsonObject row = wire.value(QStringLiteral("values")).toObject();
            const QString id = wire.value(QStringLiteral("uuid")).toString();
            row.insert(QStringLiteral("id"), id);
            if (!row.contains(QStringLiteral("rev")))
                row.insert(QStringLiteral("rev"), wire.value(QStringLiteral("rev")));
            rowsByRef.insert(name + QLatin1Char('/') + id, row);
        }
    }

    QVector<ContestedEntity> entities;
    QSet<QString> seenRefs;
    for (const QJsonValue &conflictValue : conflicts) {
        const QString ref = conflictValue.toObject().value(QStringLiteral("entity_ref")).toString();
        const int slash = ref.indexOf(QLatin1Char('/'));
        if (slash <= 0 || seenRefs.contains(ref))
            continue;
        seenRefs.insert(ref);
        const QString collection = ref.left(slash);
        QJsonObject row = rowsByRef.value(ref);
        if (row.isEmpty())
            row.insert(QStringLiteral("id"), ref.mid(slash + 1));
        if (!row.value(QStringLiteral("contested_fields")).isArray()
            || row.value(QStringLiteral("contested_fields")).toArray().isEmpty()) {
            QStringList fields;
            for (const QJsonValue &one : conflicts) {
                const QJsonObject obj = one.toObject();
                if (obj.value(QStringLiteral("entity_ref")).toString() != ref)
                    continue;
                const QString field = obj.value(QStringLiteral("field")).toString();
                if (!field.isEmpty() && !fields.contains(field))
                    fields.append(field);
            }
            row.insert(QStringLiteral("contested_fields"), QJsonArray::fromStringList(fields));
        }
        if (!row.value(QStringLiteral("contested_fields")).toArray().isEmpty())
            entities.append(ContestedEntity{collection, row});
    }

    if (entities.isEmpty()) {
        load(QString(), QJsonObject(), QJsonArray());
        return;
    }

    m_conflicts = conflicts;
    m_entities = entities;
    m_currentIndex = 0;
    m_sheetVisible = true;
    applyCurrentEntity();
    emit sheetVisibleChanged();
}

void ContestedSheetModel::nextConflict()
{
    if (m_entities.size() <= 1)
        return;
    m_currentIndex = (m_currentIndex + 1) % m_entities.size();
    applyCurrentEntity();
}

void ContestedSheetModel::previousConflict()
{
    if (m_entities.size() <= 1)
        return;
    m_currentIndex = (m_currentIndex - 1 + m_entities.size()) % m_entities.size();
    applyCurrentEntity();
}

void ContestedSheetModel::selectConflict(int index)
{
    if (index < 0 || index >= m_entities.size() || index == m_currentIndex)
        return;
    m_currentIndex = index;
    applyCurrentEntity();
}

void ContestedSheetModel::dismiss()
{
    if (!m_sheetVisible)
        return;
    m_sheetVisible = false;
    emit sheetVisibleChanged();
}

void ContestedSheetModel::reopen()
{
    if (!hasContest())
        return;
    if (!m_sheetVisible) {
        m_sheetVisible = true;
        emit sheetVisibleChanged();
    }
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
    const QString entityRef = activeEntityRef();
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

QVariantList ContestedSheetModel::replies(const QString &field) const
{
    QVariantList out;
    const QString entityRef = activeEntityRef();
    for (const QJsonValue &conflict : m_conflicts) {
        const QJsonObject obj = conflict.toObject();
        if (obj.value(QStringLiteral("entity_ref")).toString() != entityRef)
            continue;
        if (!obj.value(QStringLiteral("field")).toString().isEmpty()
            && obj.value(QStringLiteral("field")).toString() != field)
            continue;
        if (!obj.value(QStringLiteral("resolution")).toString().isEmpty())
            continue;
        const QJsonValue repliesValue = obj.value(QStringLiteral("replies"));
        if (!repliesValue.isArray())
            continue;
        for (const QJsonValue &item : repliesValue.toArray()) {
            const QJsonObject r = item.toObject();
            QVariantMap entry;
            entry.insert(QStringLiteral("by"), r.value(QStringLiteral("by")).toString());
            entry.insert(QStringLiteral("at"), r.value(QStringLiteral("at")).toString());
            entry.insert(QStringLiteral("text"), r.value(QStringLiteral("text")).toString());
            out.append(entry);
        }
    }
    const QString key = entityRef + QLatin1Char('|') + field;
    const QVariantList local = m_localReplies.value(key);
    for (const QVariant &item : local)
        out.append(item);
    return out;
}

bool ContestedSheetModel::addReply(const QString &field, const QString &author, const QString &text)
{
    const QString trimmedText = text.trimmed();
    if (trimmedText.isEmpty() || !contestedFields().contains(field))
        return false;
    const QString entityRef = activeEntityRef();
    if (entityRef.isEmpty())
        return false;
    const QString by = author.trimmed().isEmpty() ? QStringLiteral("Traveler") : author.trimmed();
    const QString at = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    QVariantMap entry;
    entry.insert(QStringLiteral("by"), by);
    entry.insert(QStringLiteral("at"), at);
    entry.insert(QStringLiteral("text"), trimmedText);

    const QString key = entityRef + QLatin1Char('|') + field;
    QVariantList list = m_localReplies.value(key);
    list.append(entry);
    m_localReplies.insert(key, list);

    emit repliesChanged();
    emit replyAdded(entityRef, field, by, trimmedText);
    return true;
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
    emit proposalQueued(m_collection);
    return true;
}

QString ContestedSheetModel::lastRefusal() const
{
    return m_refusal;
}
