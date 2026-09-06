#pragma once

#include "store/CaptureSchema.h"

#include <kvp/store/schema.h>

#include <QString>
#include <QStringList>

#include <optional>

/// TDD 01 Phase 3 step 3.5. The one declaration of every collection this device
/// keeps, for the shared kvp_store.
///
/// Step 5.1 landed `store` and imported the Brief 15 capture ledger into it.
/// This step retires the two hand-rolled last-good files beside it -
/// `DayIdentityCache` and `LeaveByCache` said in their own headers that 3.5
/// folds them into a store-backed repository - so the device keeps its durable
/// state in one shape with one write body and one declaration, rather than a
/// JSON layout per class.
///
/// Composition rather than a second table: the capture collections are still
/// `CaptureSchema`'s, the three sync bookkeeping collections are still
/// `kvp::sync::OfflineQueue::schemas()`, and this provider delegates to both. A
/// second copy of those field lists is the drift this whole layer exists to
/// stop, and the store refuses an undeclared field, so a copy that fell behind
/// would refuse rows the writer really writes. The queue hands its schemas over
/// for exactly this reason (step 3.6): an application composes them into its
/// own provider rather than re-shaping them and finding out on a crossing.
namespace DeviceSchema {

/// The whole last-good calendar as one record (Brief 10 K26). One record, not
/// one per day: a calendar half replaced by a crash would mix two trips, and
/// `FileRecordStore` has no batch, so the atomic unit has to be the row.
QString tripCalendar();

/// One record per date, keyed by the ISO date (Brief 13 K4, K14). Per-date keys
/// are why a sea day cannot inherit a port day's answer: there is no row to
/// fall through to, so a miss is a miss.
QString leaveByAnswers();

/// One record per date (Brief 11 K16's diary last-good). Raw server rows, never
/// the mapped prose, and stamped with the mapper version that wrote them: a
/// record written by another mapper is a miss rather than a remap on a guess.
QString occasionDays();

/// One record per caption subject key (Brief 09's last-good hero text). It is
/// here for the same reason the two above are: it was a hand-rolled JSON file,
/// and its write opened the destination with QIODevice::Truncate - the exact
/// shape Brief 13 finding F2 took out of the other two, still in place because
/// nothing named this third store.
QString captionLastGood();

/// One record - `id` is always "device" - carrying what this device's two
/// interrupt-time counters last read and the largest sleep it has ever been
/// seen to accumulate (Brief 15 W4). One row rather than one per boot, because
/// the fact it holds is a fact about the machine, not about a session: see
/// `mergeSleepEvidence`.
QString sleepEvidence();

/// The queue's own three collections, by name, so a caller can ask for one
/// without reaching into the library's list. They are `kvp::sync`'s, not this
/// file's: `OfflineQueue::schemas()` is what declares their fields.
QStringList syncBookkeeping();

class Provider final : public kvp::store::SchemaProvider
{
public:
    QStringList collections() const override;
    std::optional<kvp::store::CollectionSchema> schemaFor(
        const QString &collection) const override;

private:
    CaptureSchema::Provider m_capture;
};

} // namespace DeviceSchema
