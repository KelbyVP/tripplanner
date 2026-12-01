#pragma once

#include "ITripRepository.h"

#include <kvp/store/recordstore.h>
#include <kvp/sync/queue.h>
#include <kvp/sync/registry.h>

#include <QJsonValue>
#include <QString>
#include <QVector>

/// TDD 01 Phase 3 step 3.6. The writer's side of `ITripRepository`, on the
/// shared offline queue.
///
/// `enqueue` and `pending` were declared on the repository interface from
/// Brief 10 and answered by two stubs that returned nothing. This is what
/// answers them now: a durable queue over `client/store/DeviceStore`, keyed on
/// the registry `client/sync/SyncedCollections` builds out of the twinned
/// pack, so a collection nothing declares cannot leave the device.
///
/// It knows no transport, and that is the library's design rather than a gap
/// here: an envelope is built, persisted, and handed to whatever reaches a
/// server. What is missing on this device is the thing that would carry it -
/// see the step 3.6 row in `docs/tdd-01-architecture.md`.
///
/// **A second field on a row joins the envelope already waiting for it.**
/// `kvp::sync::OfflineQueue::enqueue` replaces the pending envelope for a row,
/// which is right for the queue (two envelopes for one row would merge against
/// each other's base) and wrong for a caller that changes two fields one after
/// the other. This class reads the waiting envelope back and merges into it, so
/// the second write cannot silently drop the first.
///
/// **It joins only at the same rev, and never over a held envelope.** One
/// envelope carries one `base_rev` for every field in it, and
/// `sync_lib.decideField` applies every field of an envelope whose `base_rev`
/// equals the server's without reading a base at all - so a field that joined
/// at a different rev would ride a revision its own writer never saw, which is
/// the fail-open `baseRev` was made optional to close. And a held envelope
/// shares its store key with a new one, so writing over it drops both the
/// write the server refused and the reason it gave. Both are refused.
/// What `WriteQueue::settle` did with one line of the server's answer.
///
/// D-13. A bool carried two facts that need different answers from a caller.
/// `NotSynced` is a mistake in the caller's own source - nothing declares that
/// collection, no store was asked, and no retry can ever make it land. A
/// `StoreFailed` answer is still unapplied and the collection is fine: this
/// device's disk refused, and the caller retries or reports it. Told apart,
/// a caller can do the right one; collapsed, it must guess.
enum class SettleOutcome {
    /// The server's answer was applied to the queue.
    Settled,
    /// Nothing declares that collection as synced. No store was touched.
    NotSynced,
    /// The store refused. `SettleResult::detail` carries its own sentence.
    StoreFailed,
};

struct SettleResult {
    /// Fail-closed: a default-constructed result says nothing landed.
    SettleOutcome outcome{SettleOutcome::NotSynced};
    /// The store's own sentence when `outcome` is `StoreFailed`, else empty.
    /// It is carried here rather than in a member read by a later call,
    /// because a second call would overwrite it and the caller could not tell
    /// which answer the sentence belonged to - the same collapse D-13 is.
    QString detail;
};

class WriteQueue
{
public:
    /// @param store    Not owned; must outlive this. `DeviceStore::records()`
    ///                 in production - the queue's own three collections are
    ///                 already declared there, by `DeviceSchema`.
    /// @param registry Not owned; must outlive this.
    /// @param deviceId This device's id (`kvp::core::DeviceId`). Empty refuses
    ///                 every write: `device_id` is how the server tells two
    ///                 devices' pushes apart, and an empty one makes them one.
    /// @param userId   The login this write belongs to. May be empty:
    ///                 `routes_lib.claimedBy` overwrites `user_id` with the
    ///                 token's own user before deciding anything, so what the
    ///                 client sends there is a claim, never evidence.
    WriteQueue(kvp::store::IRecordStore &store,
               const kvp::sync::CollectionRegistry &registry,
               const QString &deviceId,
               const QString &userId = QString());

    /// Queues one field change. Returns the writeId, or empty when refused -
    /// `lastRefusal()` then says why, in one sentence. Refused for: no device
    /// id, an undeclared collection, an empty row id or field, no base rev, a
    /// rev that disagrees with the envelope already waiting for the row, a row
    /// whose last write the server refused, and a store that would not take it.
    ///
    /// `updatedAt` is taken from the caller rather than a clock, because this
    /// class has no business owning one and Brief 15 already proved a device
    /// clock is a rung, not a fact. An empty one is left empty.
    QString enqueue(const FieldWrite &write, const QString &updatedAt = QString());

    /// Everything this device is still holding, over every collection the
    /// registry declares, in declaration order.
    ///
    /// Two states only, because those are the two a queue with no transport can
    /// be in: `Queued` for an envelope waiting to go out, and `Rejected` for
    /// one the server would not take, carrying the reason it gave. `Sent` and
    /// `Settled` need a transport. `Conflicted` is answered by `contested()`
    /// below rather than here: the library addresses a contested row by name
    /// and publishes no way to enumerate them, and reading its own collection
    /// from this file to build one would make a second author of its layout.
    ///
    /// A queue this device cannot READ answers with ONE `Rejected` receipt
    /// carrying no writeId and the code `queue unreadable`, and with nothing
    /// else at all.
    ///
    /// Never silence: an empty list would say nothing is waiting, which is the
    /// one thing a broken store must not be allowed to claim. Never more than
    /// one either, and never beside a partial list. Every collection reads the
    /// same `sync_queue` store one layer down, so one broken file is one fact,
    /// and a receipt per collection reported three failures for it - a number
    /// every caller here counts into the sync chip. The gathered rows are
    /// dropped with it, because this method promises everything the device is
    /// holding and a caller cannot tell a short list from a whole one. The
    /// receipt's `subject` names the read that failed and its `detail` carries
    /// the store's own sentence.
    QVector<WriteReceipt> pending() const;

    /// Applies one line of the server's answer - the rest of section 6.9's
    /// pass 1 on the writer's side. Without it a queue can only grow, and
    /// `pending()` could never report anything but `Queued`.
    ///
    /// Returns which of the three things happened, never a bare bool: see
    /// `SettleOutcome` for why the two failures are not one fact.
    SettleResult settle(const QString &collection, const kvp::sync::PushResult &result);

    /// The value this device is still asserting for one field of one row, or
    /// an Undefined value when nothing is waiting for it.
    ///
    /// It exists so a screen can paint what the device wrote rather than what
    /// the server last said, without keeping a second copy of the write beside
    /// this one - which is exactly the hand-rolled queue D-1 deleted. `Null`
    /// is a real answer here (a field cleared to nothing), so Undefined is the
    /// only "nothing waiting", and a caller must tell the two apart.
    QJsonValue pendingValue(const QString &collection, const QString &uuid,
                            const QString &field) const;

    /// The fields this device is still contesting on one row.
    QStringList contested(const QString &collection, const QString &uuid) const;

    /// The collections this device may push, in the pack's declaration order.
    ///
    /// A transport drains by asking for these rather than by naming one:
    /// `SyncedCollections` builds the registry out of the twinned pack, and a
    /// hand-written list here would be a second author of what may leave the
    /// device (I1).
    QStringList collections() const;

    /// Everything waiting to go out for one collection, as the wire objects of
    /// section 6.9 - `{uuid, user_id, updated_at, deleted, device_id,
    /// base_rev, changed}`, built by `kvp::sync::ToJson`.
    ///
    /// `pending()` answers a SCREEN (how many writes is this device holding,
    /// and did any come back refused); this answers a TRANSPORT. It is read off
    /// the queue rather than rebuilt from whatever row the caller has in hand,
    /// because the envelope on disk carries the base and the rev the writer
    /// saw, and those two are what make the server's answer a merge rather
    /// than an overwrite.
    ///
    /// Fail-closed the same way `pendingValue` is: a collection nothing
    /// declares, and a queue this device cannot read, both offer NOTHING. An
    /// envelope the server already refused is not offered again either - the
    /// library holds it, and re-sending it would ask the same question that was
    /// already answered.
    QVector<QJsonObject> outbound(const QString &collection) const;

    /// Why the last `enqueue` refused. Empty after one that was taken.
    QString lastRefusal() const;

    /// One row is one envelope, so two fields of one row share a writeId. That
    /// is the truth of it rather than a shortcut: the server answers per row.
    static QString writeIdFor(const QString &collection, const QString &uuid);

    /// Updates the baseline for a row from a remote push.
    void applyRemote(const QString &collection, const QString &uuid, int remoteRev, const QJsonObject &remoteValues);
    int baseRev(const QString &collection, const QString &uuid) const;
    QJsonObject baseValues(const QString &collection, const QString &uuid) const;

private:
    QString refuse(const QString &reason);
    QString admitWrite(const FieldWrite &write) const;
    QString heldReason(const QVector<kvp::sync::HeldEnvelope> &stuck, const QString &uuid) const;
    bool joinWaiting(const QVector<kvp::sync::PushEnvelope> &waiting, const FieldWrite &write,
                     kvp::sync::PushEnvelope *envelope, QString *refusal) const;
    static void setChangedField(kvp::sync::PushEnvelope *envelope, const FieldWrite &write);

    struct BaselineEntry {
        int rev{0};
        QJsonObject values;
    };

    const kvp::sync::CollectionRegistry &m_registry;
    kvp::sync::OfflineQueue m_queue;
    QString m_deviceId;
    QString m_userId;
    QString m_refusal;
    QHash<QString, BaselineEntry> m_baselines;
};
