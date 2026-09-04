#pragma once

#include "DayIdentity.h"
#include "store/DeviceStore.h"

#include <QString>

/// Brief 10 last-good day calendar: the whole trip, not one visible day (K26).
///
/// TDD 01 Phase 3 step 3.5 (done). This was an interim store - one hand-rolled
/// JSON file with a layout only this class knew - and it now keeps the same
/// calendar as one record in the shared `kvp_store`, declared by
/// `DeviceSchema::tripCalendar()`. Its public shape did not change, which is
/// what the interim note asked for: every read and write stays behind
/// ITripRepository, so the swap changed no ViewModel.
///
/// ONE RECORD, not one per day. `FileRecordStore` has no batch, so seventeen
/// rows written one at a time could be interrupted half way and leave a
/// calendar made of two different trips. The atomic unit has to be the thing
/// that must not be half replaced, and that is the calendar.
///
/// On disk, inside that record: server fields plus live_date, every key named
/// and typed. No portTitle, no dayNumber, no untyped bag - a later brief that
/// needs a new day field adds a named field to DayIdentityRow, to write(), and
/// to read(). read() re-runs projectSnapshot, so Halifax is day 3 again after a
/// round trip.
///
/// Neither call throws. A miss leaves the caller's snapshot untouched, because
/// last-good must never blank a painted line (K5). The write is the store's,
/// which commits tmp-then-rename through `kvp::WriteFileAtomic`, so an
/// interrupted one leaves the previous calendar intact rather than a truncated
/// stub - the same promise, one layer down.
class DayIdentityCache
{
public:
    /// Tests pass a temp path. Production passes AppDataLocation + "/days". An
    /// empty root is a cache that never writes and never hits, rather than one
    /// that drops a file beside the working directory.
    explicit DayIdentityCache(const QString &root);

    /// <root>/trip_calendar.json, absolute. Empty for an empty root.
    QString filePath() const;

    /// Writes the full calendar. False on an empty day list or a store that
    /// refuses.
    bool write(const DayIdentitySnapshot &snapshot);

    /// True and fills *out on a hit. False on a missing record, a store that
    /// cannot be read, or a calendar whose every row was unusable; *out is then
    /// left as it was.
    bool read(DayIdentitySnapshot *out) const;

private:
    DeviceStore m_store;
};
