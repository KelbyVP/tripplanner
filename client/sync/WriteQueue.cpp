#include "sync/WriteQueue.h"
#include "sync/WriteProject.h"

#include <QSet>

using kvp::sync::FieldChange;
using kvp::sync::HeldEnvelope;
using kvp::sync::PushEnvelope;
using kvp::sync::PushResult;

namespace {

/// The code a receipt carries when this device could not read its own queue.
/// A stable word rather than the store's sentence, because a caller branches
/// on it and the sentence is for a log.
const QLatin1String kUnreadable("queue unreadable");
const QLatin1String kQueueStore("sync_queue");
const QLatin1String kContestedStore("sync_contested");

QString storeRowKey(const QString &collection, const QString &uuid)
{
    return collection + QLatin1Char('|') + uuid;
}

QString extractDeletedUuid(const QJsonValue &entry)
{
    if (entry.isString())
        return entry.toString().trimmed();
    if (entry.isObject()) {
        const QJsonObject obj = entry.toObject();
        const QString uuid = obj.value(QStringLiteral("uuid")).toString().trimmed();
        if (!uuid.isEmpty())
            return uuid;
        return obj.value(QStringLiteral("id")).toString().trimmed();
    }
    return {};
}

QStringList stringListOf(const QJsonArray &array)
{
    QStringList out;
    for (const QJsonValue &item : array) {
        const QString text = item.toString().trimmed();
        if (!text.isEmpty() && !out.contains(text))
            out.append(text);
    }
    return out;
}

QJsonObject buildMergedRow(const QString &uuid, int rev, const QJsonObject &baseValues,
                           const PushEnvelope *pendingEnvelope)
{
    if (pendingEnvelope && pendingEnvelope->deleted)
        return {};
    QJsonObject row = baseValues;
    row.insert(QStringLiteral("id"), uuid);
    row.insert(QStringLiteral("uuid"), uuid);
    row.insert(QStringLiteral("rev"), rev);
    if (pendingEnvelope) {
        for (auto it = pendingEnvelope->changed.constBegin();
             it != pendingEnvelope->changed.constEnd(); ++it) {
            row.insert(it.key(), it.value().value);
        }
    }
    return row;
}

} // namespace

WriteQueue::WriteQueue(kvp::store::IRecordStore &store,
                       const kvp::sync::CollectionRegistry &registry,
                       const QString &deviceId,
                       const QString &userId)
    : m_store(store)
    , m_registry(registry)
    , m_queue(store, registry)
    , m_deviceId(deviceId)
    , m_userId(userId)
{
}

QString WriteQueue::deviceId() const
{
    return m_deviceId;
}

QString WriteQueue::writeIdFor(const QString &collection, const QString &uuid)
{
    return collection + QLatin1Char('/') + uuid;
}

QString WriteQueue::refuse(const QString &reason)
{
    m_refusal = reason;
    return {};
}

QString WriteQueue::lastRefusal() const
{
    return m_refusal;
}

QString WriteQueue::admitWrite(const FieldWrite &write) const
{
    if (m_deviceId.isEmpty()) {
        return QStringLiteral(
            "this queue has no device id, so an envelope could not say which device wrote it");
    }
    if (!m_registry.syncs(write.collection)) {
        return QStringLiteral("nothing declares %1 as a synced collection, so a row "
                              "there cannot leave this device")
            .arg(write.collection.isEmpty() ? QStringLiteral("an unnamed collection") : write.collection);
    }
    if (write.uuid.isEmpty())
        return QStringLiteral("a write with no row id names no row");
    if (write.field.isEmpty())
        return QStringLiteral("a write with no field name changes nothing");
    if (!write.baseRev.has_value()) {
        return QStringLiteral(
            "a write with no base rev cannot be merged: the server reads base_rev == rev as a "
            "sequential write, so a rev this device never saw would win one");
    }
    return {};
}

QString WriteQueue::heldReason(const QVector<HeldEnvelope> &stuck, const QString &uuid) const
{
    for (const HeldEnvelope &refused : stuck) {
        if (refused.envelope.uuid != uuid)
            continue;
        return QStringLiteral("the server would not take this row's last write (%1), and "
                              "a new envelope would be written over it, dropping that "
                              "write and the reason with it")
            .arg(refused.reason);
    }
    return {};
}

bool WriteQueue::joinWaiting(const QVector<PushEnvelope> &waiting, const FieldWrite &write,
                             PushEnvelope *envelope, QString *refusal) const
{
    bool joining = false;
    for (const PushEnvelope &queued : waiting) {
        if (queued.uuid != write.uuid)
            continue;
        *envelope = queued;
        joining = true;
        break;
    }
    if (!joining) {
        envelope->uuid = write.uuid;
        envelope->deviceId = m_deviceId;
        envelope->userId = m_userId;
        envelope->baseRev = *write.baseRev;
        return true;
    }
    if (envelope->baseRev != *write.baseRev) {
        *refusal = QStringLiteral("this row is already waiting to go out against rev %1, and "
                                  "a write read against rev %2 cannot join it: one envelope "
                                  "carries one base rev for every field in it")
                       .arg(envelope->baseRev)
                       .arg(*write.baseRev);
        return false;
    }
    return true;
}

void WriteQueue::setChangedField(PushEnvelope *envelope, const FieldWrite &write)
{
    const auto changed = envelope->changed.find(write.field);
    if (changed == envelope->changed.end())
        envelope->changed.insert(write.field, FieldChange{write.base, write.value});
    else
        changed->value = write.value;
}

QString WriteQueue::enqueue(const FieldWrite &write, const QString &updatedAt)
{
    m_refusal.clear();
    const QString admitted = admitWrite(write);
    if (!admitted.isEmpty())
        return refuse(admitted);

    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(write.collection);
    const kvp::Result<QVector<HeldEnvelope>> stuck = m_queue.held(write.collection);
    if (!waiting.ok() || !stuck.ok())
        return refuse((waiting.ok() ? stuck.error() : waiting.error()).message);

    const QString held = heldReason(stuck.value(), write.uuid);
    if (!held.isEmpty())
        return refuse(held);

    PushEnvelope envelope;
    QString refusal;
    if (!joinWaiting(waiting.value(), write, &envelope, &refusal))
        return refuse(refusal);
    envelope.updatedAt = updatedAt;
    setChangedField(&envelope, write);

    const kvp::Result<void> queued = m_queue.enqueue(write.collection, envelope);
    if (!queued.ok())
        return refuse(queued.error().message);
    return writeIdFor(write.collection, write.uuid);
}

QVector<WriteReceipt> WriteQueue::pending() const
{
    QVector<WriteReceipt> out;
    for (const QString &collection : m_registry.collections()) {
        const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(collection);
        const kvp::Result<QVector<HeldEnvelope>> held = m_queue.held(collection);
        if (!waiting.ok() || !held.ok()) {
            const kvp::Error why = waiting.ok() ? held.error() : waiting.error();
            return {WriteReceipt{QString(), WriteState::Rejected,
                                 RepoError{QString(kUnreadable), collection, why.message}}};
        }
        for (const PushEnvelope &envelope : waiting.value()) {
            out.append(WriteReceipt{writeIdFor(collection, envelope.uuid),
                                    WriteState::Queued, RepoError{}});
        }
        for (const HeldEnvelope &stuck : held.value()) {
            out.append(WriteReceipt{writeIdFor(collection, stuck.envelope.uuid),
                                    WriteState::Rejected,
                                    RepoError{stuck.reason, collection, QString()}});
        }
    }
    return out;
}

SettleResult WriteQueue::settle(const QString &collection, const PushResult &result)
{
    if (!m_registry.syncs(collection))
        return SettleResult{SettleOutcome::NotSynced, QString()};

    const kvp::Result<void> applied = m_queue.applyResult(collection, result);
    if (!applied.ok())
        return SettleResult{SettleOutcome::StoreFailed, applied.error().message};
    return SettleResult{SettleOutcome::Settled, QString()};
}

QJsonValue WriteQueue::pendingValue(const QString &collection, const QString &uuid,
                                    const QString &field) const
{
    const QJsonValue nothing(QJsonValue::Undefined);
    if (!m_registry.syncs(collection))
        return nothing;
    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(collection);
    if (!waiting.ok())
        return nothing;
    for (const PushEnvelope &envelope : waiting.value()) {
        if (envelope.uuid != uuid)
            continue;
        const auto changed = envelope.changed.constFind(field);
        if (changed != envelope.changed.constEnd())
            return changed->value;
    }
    return nothing;
}

QStringList WriteQueue::collections() const
{
    return m_registry.collections();
}

QVector<QJsonObject> WriteQueue::outbound(const QString &collection) const
{
    if (!m_registry.syncs(collection))
        return {};
    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(collection);
    if (!waiting.ok())
        return {};
    QVector<QJsonObject> rows;
    rows.reserve(waiting.value().size());
    for (const PushEnvelope &envelope : waiting.value())
        rows.append(kvp::sync::ToJson(envelope));
    return rows;
}

QStringList WriteQueue::contested(const QString &collection, const QString &uuid) const
{
    if (!m_registry.syncs(collection))
        return {};
    const kvp::Result<QStringList> fields = m_queue.contestedFields(collection, uuid);
    return fields.ok() ? fields.value() : QStringList();
}

void WriteQueue::applyRemote(const QString &collection, const QString &uuid, int remoteRev,
                             const QJsonObject &remoteValues)
{
    if (!m_registry.syncs(collection))
        return;

    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(collection);
    if (waiting.ok()) {
        PushEnvelope envelope;
        bool joining = false;
        for (const PushEnvelope &queued : waiting.value()) {
            if (queued.uuid == uuid) {
                envelope = queued;
                joining = true;
                break;
            }
        }

        if (joining) {
            envelope.baseRev = remoteRev;
            for (auto it = envelope.changed.begin(); it != envelope.changed.end(); ++it) {
                if (remoteValues.contains(it.key())) {
                    it->base = remoteValues.value(it.key());
                } else {
                    it->base = QJsonValue(QJsonValue::Null);
                }
            }
            const kvp::Result<void> saved = m_queue.enqueue(collection, envelope);
            if (!saved.ok())
                return;
        }
    }

    m_baselines.insert(writeIdFor(collection, uuid), {remoteRev, remoteValues});
    QStringList &order = m_remoteOrder[collection];
    if (!order.contains(uuid))
        order.append(uuid);
}

int WriteQueue::baseRev(const QString &collection, const QString &uuid) const
{
    return m_baselines.value(writeIdFor(collection, uuid)).rev;
}

QJsonObject WriteQueue::baseValues(const QString &collection, const QString &uuid) const
{
    return m_baselines.value(writeIdFor(collection, uuid)).values;
}

void WriteQueue::upsertContestedMark(const QString &collection, const QString &uuid,
                                     const QStringList &fields)
{
    if (fields.isEmpty()) {
        clearContestedMark(collection, uuid);
        return;
    }
    const QString key = storeRowKey(collection, uuid);
    QJsonObject mark;
    mark.insert(QStringLiteral("id"), key);
    mark.insert(QStringLiteral("collection"), collection);
    mark.insert(QStringLiteral("uuid"), uuid);
    mark.insert(QStringLiteral("fields"), QJsonArray::fromStringList(fields));
    m_store.upsert(QString(kContestedStore), mark);
}

void WriteQueue::clearContestedMark(const QString &collection, const QString &uuid)
{
    m_store.remove(QString(kContestedStore), storeRowKey(collection, uuid));
}

void WriteQueue::applyRemotePull(const QString &collection, const QJsonArray &rows,
                                 const QJsonArray &deletedIds)
{
    if (!m_registry.syncs(collection))
        return;

    QSet<QString> deletedSet;
    QStringList deletedList;
    auto markDeleted = [&](const QString &uuid) {
        if (uuid.isEmpty() || deletedSet.contains(uuid))
            return;
        deletedSet.insert(uuid);
        deletedList.append(uuid);
    };

    for (const QJsonValue &entry : deletedIds)
        markDeleted(extractDeletedUuid(entry));

    for (const QJsonValue &rowVal : rows) {
        if (!rowVal.isObject())
            continue;
        const QJsonObject wire = rowVal.toObject();
        QString uuid = wire.value(QStringLiteral("uuid")).toString().trimmed();
        if (uuid.isEmpty())
            uuid = wire.value(QStringLiteral("id")).toString().trimmed();
        const QJsonObject values = wire.value(QStringLiteral("values")).toObject();
        if (wire.value(QStringLiteral("deleted")).toBool()
            || values.value(QStringLiteral("__deleted")).toBool()) {
            markDeleted(uuid);
        }
    }

    const std::optional<kvp::sync::SyncedCollection> declared = m_registry.lookup(collection);
    for (const QString &delUuid : deletedList) {
        m_baselines.remove(writeIdFor(collection, delUuid));
        m_remoteOrder[collection].removeAll(delUuid);
        m_store.remove(QString(kQueueStore), storeRowKey(collection, delUuid));
        clearContestedMark(collection, delUuid);
        if (declared.has_value() && declared->tombstones) {
            m_queue.recordTombstone(
                kvp::sync::Tombstone{collection, delUuid, QString(), m_deviceId});
        }
    }

    QHash<QString, PushEnvelope> pendingByUuid;
    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(collection);
    if (waiting.ok()) {
        for (const PushEnvelope &env : waiting.value())
            pendingByUuid.insert(env.uuid, env);
    }

    for (const QJsonValue &rowVal : rows) {
        if (!rowVal.isObject())
            continue;
        const QJsonObject wire = rowVal.toObject();
        QString uuid = wire.value(QStringLiteral("uuid")).toString().trimmed();
        if (uuid.isEmpty())
            uuid = wire.value(QStringLiteral("id")).toString().trimmed();
        if (uuid.isEmpty() || deletedSet.contains(uuid))
            continue;

        QJsonObject remoteValues;
        if (wire.value(QStringLiteral("values")).isObject()) {
            remoteValues = wire.value(QStringLiteral("values")).toObject();
        } else {
            remoteValues = wire;
            remoteValues.remove(QStringLiteral("uuid"));
        }

        std::optional<int> parsedRev = WriteProject::readRev(wire);
        if (!parsedRev.has_value())
            parsedRev = WriteProject::readRev(remoteValues);
        const int remoteRev = parsedRev.value_or(0);

        const QString baselineKey = writeIdFor(collection, uuid);
        const bool hadBaseline = m_baselines.contains(baselineKey);
        const int previousRev = hadBaseline ? m_baselines.value(baselineKey).rev : 0;

        m_baselines.insert(baselineKey, BaselineEntry{remoteRev, remoteValues});
        QStringList &order = m_remoteOrder[collection];
        if (!order.contains(uuid))
            order.append(uuid);

        if (pendingByUuid.contains(uuid)) {
            PushEnvelope env = pendingByUuid.value(uuid);
            if (!env.deleted) {
                if (remoteRev >= env.baseRev) {
                    QStringList matchedFields;
                    for (auto it = env.changed.constBegin(); it != env.changed.constEnd(); ++it) {
                        if (remoteValues.contains(it.key())
                            && remoteValues.value(it.key()) == it.value().value) {
                            matchedFields.append(it.key());
                        } else if (!remoteValues.contains(it.key()) && it.value().value.isNull()) {
                            matchedFields.append(it.key());
                        }
                    }
                    for (const QString &field : matchedFields)
                        env.changed.remove(field);
                }

                if (env.changed.isEmpty()) {
                    m_store.remove(QString(kQueueStore), storeRowKey(collection, uuid));
                } else {
                    env.baseRev = remoteRev;
                    for (auto it = env.changed.begin(); it != env.changed.end(); ++it) {
                        it->base = remoteValues.contains(it.key())
                            ? remoteValues.value(it.key())
                            : QJsonValue(QJsonValue::Null);
                    }
                    m_queue.enqueue(collection, env);
                }
            }
        }

        if (remoteValues.contains(QStringLiteral("contested_fields"))
            && remoteValues.value(QStringLiteral("contested_fields")).isArray()) {
            const QStringList remoteContested =
                stringListOf(remoteValues.value(QStringLiteral("contested_fields")).toArray());
            upsertContestedMark(collection, uuid, remoteContested);
        } else if (hadBaseline && remoteRev > previousRev) {
            clearContestedMark(collection, uuid);
        }
    }
}

void WriteQueue::applyPull(const QJsonArray &collections)
{
    bool sawConflictsLine = false;
    QHash<QString, QStringList> openConflictsByRef;
    QStringList pulledSyncedCollections;

    for (const QJsonValue &lineValue : collections) {
        const QJsonObject line = lineValue.toObject();
        const QString name = line.value(QStringLiteral("collection")).toString().trimmed();
        const QJsonArray rows = line.value(QStringLiteral("rows")).toArray();
        if (name == QLatin1String("conflicts")) {
            sawConflictsLine = true;
            for (const QJsonValue &rowVal : rows) {
                const QJsonObject wire = rowVal.toObject();
                const QJsonObject values = wire.value(QStringLiteral("values")).isObject()
                    ? wire.value(QStringLiteral("values")).toObject()
                    : wire;
                if (!values.value(QStringLiteral("resolution")).toString().trimmed().isEmpty())
                    continue;
                const QString ref = values.value(QStringLiteral("entity_ref")).toString().trimmed();
                const QString field = values.value(QStringLiteral("field")).toString().trimmed();
                if (!ref.isEmpty() && !field.isEmpty()) {
                    QStringList &fields = openConflictsByRef[ref];
                    if (!fields.contains(field))
                        fields.append(field);
                }
            }
            continue;
        }
        if (!m_registry.syncs(name))
            continue;
        QJsonArray deleted = line.value(QStringLiteral("deleted")).toArray();
        if (deleted.isEmpty())
            deleted = line.value(QStringLiteral("deleted_ids")).toArray();
        if (deleted.isEmpty())
            deleted = line.value(QStringLiteral("tombstones")).toArray();
        applyRemotePull(name, rows, deleted);
        if (!pulledSyncedCollections.contains(name))
            pulledSyncedCollections.append(name);
    }

    if (!sawConflictsLine)
        return;

    for (const QString &collection : pulledSyncedCollections) {
        const QStringList uuids = m_remoteOrder.value(collection);
        for (const QString &uuid : uuids) {
            const QString ref = writeIdFor(collection, uuid);
            if (openConflictsByRef.contains(ref)) {
                upsertContestedMark(collection, uuid, openConflictsByRef.value(ref));
            } else {
                const QJsonObject vals = m_baselines.value(ref).values;
                const QStringList rowContested =
                    stringListOf(vals.value(QStringLiteral("contested_fields")).toArray());
                if (rowContested.isEmpty())
                    clearContestedMark(collection, uuid);
            }
        }
    }
}

QJsonObject WriteQueue::remoteRow(const QString &collection, const QString &uuid) const
{
    if (!m_registry.syncs(collection) || uuid.isEmpty())
        return {};
    const QString key = writeIdFor(collection, uuid);
    if (!m_baselines.contains(key))
        return {};
    const BaselineEntry &entry = m_baselines.value(key);

    const PushEnvelope *overlay = nullptr;
    PushEnvelope matched;
    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(collection);
    if (waiting.ok()) {
        for (const PushEnvelope &env : waiting.value()) {
            if (env.uuid == uuid) {
                matched = env;
                overlay = &matched;
                break;
            }
        }
    }
    return buildMergedRow(uuid, entry.rev, entry.values, overlay);
}

QJsonArray WriteQueue::remoteRows(const QString &collection) const
{
    QJsonArray out;
    if (!m_registry.syncs(collection))
        return out;

    QHash<QString, PushEnvelope> pendingByUuid;
    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(collection);
    if (waiting.ok()) {
        for (const PushEnvelope &env : waiting.value())
            pendingByUuid.insert(env.uuid, env);
    }

    const QStringList order = m_remoteOrder.value(collection);
    for (const QString &uuid : order) {
        const QString key = writeIdFor(collection, uuid);
        if (!m_baselines.contains(key))
            continue;
        const BaselineEntry &entry = m_baselines.value(key);
        const PushEnvelope *overlay =
            pendingByUuid.contains(uuid) ? &pendingByUuid[uuid] : nullptr;
        const QJsonObject merged = buildMergedRow(uuid, entry.rev, entry.values, overlay);
        if (!merged.isEmpty())
            out.append(merged);
    }
    return out;
}
