#pragma once

#include "DayIdentity.h"

#include <QString>

/// Brief 10 last-good day calendar: <root>/last-good.json, the whole trip, not
/// one visible day (K26).
///
/// THIS FILE IS AN INTERIM STORE. TDD 01 Phase 3 step 3.5 folds it into
/// LocalStoreRepository on SQLite, and this class retires at that step. Keep
/// every read and write behind ITripRepository so that swap changes no
/// ViewModel.
///
/// On disk: server fields plus liveDate, every key named and typed. No
/// portTitle, no dayNumber, no untyped bag - a later brief that needs a new day
/// field adds a named field to DayIdentityRow, to write(), and to read().
/// read() re-runs projectSnapshot, so Halifax is day 3 again after a round trip.
///
/// Neither call throws. A miss leaves the caller's snapshot untouched, because
/// last-good must never blank a painted line (K5). The write goes through
/// JsonFileStore, so an interrupted one leaves the previous calendar intact
/// rather than a truncated stub - which is the same promise, one layer down.
class DayIdentityCache
{
public:
    /// Tests pass a temp path. Production passes AppDataLocation + "/days".
    explicit DayIdentityCache(const QString &root);

    /// <root>/last-good.json, absolute.
    QString filePath() const;

    /// Writes the full calendar. False on an empty day list or an I/O failure.
    bool write(const DayIdentitySnapshot &snapshot);

    /// True and fills *out on a hit. False on a missing file, unreadable JSON,
    /// a missing days array, or an empty one; *out is then left as it was.
    bool read(DayIdentitySnapshot *out) const;

private:
    QString m_root;
};
