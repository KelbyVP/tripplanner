#include "sync/WriteQueue.h"

using kvp::sync::FieldChange;
using kvp::sync::HeldEnvelope;
using kvp::sync::PushEnvelope;
using kvp::sync::PushResult;

namespace {

/// The code a receipt carries when this device could not read its own queue.
/// A stable word rather than the store's sentence, because a caller branches
/// on it and the sentence is for a log.
const QLatin1String kUnreadable("queue unreadable");

} // namespace

WriteQueue::WriteQueue(kvp::store::IRecordStore &store,
                       const kvp::sync::CollectionRegistry &registry,
                       const QString &deviceId,
                       const QString &userId)
    : m_registry(registry)
    , m_queue(store, registry)
    , m_deviceId(deviceId)
    , m_userId(userId)
{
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

QString WriteQueue::enqueue(const FieldWrite &write, const QString &updatedAt)
{
    m_refusal.clear();

    if (m_deviceId.isEmpty()) {
        return refuse(QStringLiteral(
            "this queue has no device id, so an envelope could not say which device wrote it"));
    }
    if (!m_registry.syncs(write.collection)) {
        return refuse(QStringLiteral("nothing declares %1 as a synced collection, so a row "
                                     "there cannot leave this device")
                          .arg(write.collection.isEmpty()
                                   ? QStringLiteral("an unnamed collection")
                                   : write.collection));
    }
    if (write.uuid.isEmpty())
        return refuse(QStringLiteral("a write with no row id names no row"));
    if (write.field.isEmpty())
        return refuse(QStringLiteral("a write with no field name changes nothing"));
    if (!write.baseRev.has_value()) {
        return refuse(QStringLiteral(
            "a write with no base rev cannot be merged: the server reads base_rev == rev as a "
            "sequential write, so a rev this device never saw would win one"));
    }

    // Both halves of the queue file, asked together. They read the same file one
    // layer down, so they fail together, and one guard over the pair is one line
    // to cover rather than a second no store shape can reach on its own.
    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(write.collection);
    const kvp::Result<QVector<HeldEnvelope>> stuck = m_queue.held(write.collection);
    if (!waiting.ok() || !stuck.ok())
        return refuse((waiting.ok() ? stuck.error() : waiting.error()).message);

    // A held envelope and a new one for this row are the SAME store row -
    // `OfflineQueue` keys the queue on collection|uuid - so writing one would
    // replace the other. Held is what the library does instead of dropping a
    // write the server refused, precisely so the write and its reason survive
    // to be shown; overwriting it drops both and reports Queued where the
    // writer had been told Rejected. The row has to be settled first.
    for (const HeldEnvelope &refused : stuck.value()) {
        if (refused.envelope.uuid != write.uuid)
            continue;
        return refuse(QStringLiteral("the server would not take this row's last write (%1), and "
                                     "a new envelope would be written over it, dropping that "
                                     "write and the reason with it")
                          .arg(refused.reason));
    }

    // The envelope already waiting for this row, if there is one. The library
    // replaces rather than merges - two envelopes for one row would merge
    // against each other's base - so joining them is this class's job.
    PushEnvelope envelope;
    bool joining = false;
    for (const PushEnvelope &queued : waiting.value()) {
        if (queued.uuid != write.uuid)
            continue;
        envelope = queued;
        joining = true;
        break;
    }
    if (!joining) {
        envelope.uuid = write.uuid;
        envelope.deviceId = m_deviceId;
        envelope.userId = m_userId;
        // Only the first write of a row sets the rev. Every later field must
        // agree with it rather than ride it - see the refusal below.
        envelope.baseRev = *write.baseRev;
    } else if (envelope.baseRev != *write.baseRev) {
        // One envelope carries ONE base_rev for the whole row, and
        // `sync_lib.decideField` applies every field of an envelope whose
        // base_rev equals the server's without reading a base at all. A field
        // that joined while carrying a different rev would therefore ride a
        // revision its own writer never saw - the fail-open this class refuses
        // three lines up, one path along. There is no sound rebase either:
        // each waiting field states what it was changed FROM at the rev it was
        // read at, and no single rev makes all of them true at once. So the
        // row moved, and the write that read it later has to be told.
        return refuse(QStringLiteral("this row is already waiting to go out against rev %1, and "
                                     "a write read against rev %2 cannot join it: one envelope "
                                     "carries one base rev for every field in it")
                          .arg(envelope.baseRev)
                          .arg(*write.baseRev));
    }
    envelope.updatedAt = updatedAt;

    const auto changed = envelope.changed.find(write.field);
    if (changed == envelope.changed.end()) {
        envelope.changed.insert(write.field, FieldChange{write.base, write.value});
    } else {
        // The base stays what the SERVER last showed this writer. Two local
        // edits in a row are one edit to merge, and taking the second one's
        // base would hand the server a change from a value it never held.
        changed->value = write.value;
    }

    const kvp::Result<void> queued = m_queue.enqueue(write.collection, envelope);
    if (!queued.ok())
        return refuse(queued.error().message);
    return writeIdFor(write.collection, write.uuid);
}

QVector<WriteReceipt> WriteQueue::pending() const
{
    QVector<WriteReceipt> out;
    for (const QString &collection : m_registry.collections()) {
        // Both halves are asked before either is reported. They read the same
        // file one layer down, so they fail together, and one guard over the
        // pair is one line to cover rather than a second that no store shape
        // can reach on its own.
        const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(collection);
        const kvp::Result<QVector<HeldEnvelope>> held = m_queue.held(collection);
        if (!waiting.ok() || !held.ok()) {
            // Never an empty answer: "nothing is waiting" and "this device
            // cannot read what is waiting" are different facts, and reporting
            // the second as the first is how a queue loses a write in silence.
            //
            // One receipt, and only that one. Every collection reads the same
            // `sync_queue` store one layer down, so a read that failed for one
            // has failed for all, and a receipt per collection turned one broken
            // file into three failures - which every caller of this method
            // counts (`FrameViewModel`, `TodayViewModel` and `LeaveByViewModel`
            // all paint `pending().size()` into the sync chip). The rows already
            // gathered go with it: this method promises everything the device is
            // holding, and a caller cannot tell a short list from a whole one,
            // so a partial list beside a failure marker would be painted as the
            // truth. The subject names the read that actually failed, so a log
            // has something to point at.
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
    // A precondition, and it reads as one: nothing declares this collection, so
    // there is no queue for the answer to land in and no store is asked. It is
    // not an I/O failure and a caller must not retry it - that is the whole of
    // D-13, and it is why this returns a named outcome rather than a `false`
    // the caller has to interpret.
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
    // Undefined, never Null: a field cleared to nothing is a write this device
    // really is asserting, and a caller that could not tell the two apart would
    // paint the server's old value over it.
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

void WriteQueue::applyRemote(const QString &collection, const QString &uuid, int remoteRev, const QJsonObject &remoteValues)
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
            m_queue.enqueue(collection, envelope);
        }
    }

    m_baselines.insert(writeIdFor(collection, uuid), {remoteRev, remoteValues});
}

int WriteQueue::baseRev(const QString &collection, const QString &uuid) const
{
    return m_baselines.value(writeIdFor(collection, uuid)).rev;
}

QJsonObject WriteQueue::baseValues(const QString &collection, const QString &uuid) const
{
    return m_baselines.value(writeIdFor(collection, uuid)).values;
}
