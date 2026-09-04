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

    const kvp::Result<QVector<PushEnvelope>> waiting = m_queue.pending(write.collection);
    if (!waiting.ok())
        return refuse(waiting.error().message);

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
        // Only the first write of a row sets the rev, and every later field
        // rides the same one. A second write cannot advance it: the row has
        // not been pushed, so the revision this device is merging against is
        // still the one it read.
        envelope.baseRev = *write.baseRev;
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
            const kvp::Error why = waiting.ok() ? held.error() : waiting.error();
            out.append(WriteReceipt{QString(), WriteState::Rejected,
                                    RepoError{QString(kUnreadable), collection, why.message}});
            continue;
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

bool WriteQueue::settle(const QString &collection, const PushResult &result)
{
    if (!m_registry.syncs(collection))
        return false;
    return m_queue.applyResult(collection, result).ok();
}

QStringList WriteQueue::contested(const QString &collection, const QString &uuid) const
{
    if (!m_registry.syncs(collection))
        return {};
    const kvp::Result<QStringList> fields = m_queue.contestedFields(collection, uuid);
    return fields.ok() ? fields.value() : QStringList();
}
