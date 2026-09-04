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
/// `CaptureSchema`'s, and this provider delegates to it. A second copy of those
/// field lists is the drift this whole layer exists to stop, and the store
/// refuses an undeclared field, so a copy that fell behind would refuse rows
/// the ledger really writes.
namespace DeviceSchema {

/// The whole last-good calendar as one record (Brief 10 K26). One record, not
/// one per day: a calendar half replaced by a crash would mix two trips, and
/// `FileRecordStore` has no batch, so the atomic unit has to be the row.
QString tripCalendar();

/// One record per date, keyed by the ISO date (Brief 13 K4, K14). Per-date keys
/// are why a sea day cannot inherit a port day's answer: there is no row to
/// fall through to, so a miss is a miss.
QString leaveByAnswers();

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
