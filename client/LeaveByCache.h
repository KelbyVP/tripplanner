#pragma once

#include "LeaveByTypes.h"
#include "store/DeviceStore.h"

#include <QDate>
#include <QString>

/// Brief 13 K4: the last-good leave-by answer, one record per date.
///
/// TDD 01 Phase 3 step 3.5 (done). This was an interim store - one hand-rolled
/// JSON file per date, with a layout only this class knew - and it now keeps
/// the same answers as records in the shared `kvp_store`, declared by
/// `DeviceSchema::leaveByAnswers()`. Its public shape did not change, which is
/// what the interim note asked for: every read and write stays behind the
/// ViewModel, so the swap changed no QML.
///
/// One RECORD per date, where it used to be one FILE per date. Per-date keys
/// are the reason a sea day cannot inherit Halifax's answer: there is no row to
/// fall through to, so a miss is a miss (K14). What changed is only where the
/// rows live; what a date resolves to did not.
///
/// On disk: the snapshot, the inputs it came from, the engine version that
/// produced it, and the inputs hash. Every key named and typed, no untyped bag,
/// and the store refuses a field nothing declared. What is deliberately absent
/// (K4): group rows, which belong to the repository; the demo offset, which is
/// a test lever that must not survive a restart; and any notification id, which
/// belongs to the notifier.
///
/// The version constant is the engine header's, read rather than restated -
/// tst_leave_by_engine pins it there, beside the rules it versions, and this
/// file must not spell it even in a comment. A snapshot written by a formula
/// this build no longer runs is a miss, not a paint.
///
/// The write is the store's, so an interrupted write leaves the previous good
/// answer intact. Neither call here throws.
class LeaveByCache
{
public:
    /// Tests pass a temp path. Production passes AppDataLocation + "/leaveby".
    ///
    /// An empty root is a store that never writes and never hits: a ViewModel
    /// built without one does no file I/O at all, rather than dropping files
    /// beside the working directory.
    explicit LeaveByCache(const QString &root);

    /// Points the cache at another directory, keeping one cache object where
    /// the ViewModel holds it by value (TDD 6.4.7's second amendment). It
    /// replaces an assignment that could not survive the store's own
    /// non-copyable shape, and it says what the caller means: the root moved,
    /// not the cache.
    void setRoot(const QString &root);

    /// <root>/leave_by_answers.json, absolute - one file for every date now,
    /// where there used to be one per date. Empty for an empty root, so no
    /// caller can be handed a path that names no file.
    QString filePath() const;

    /// Writes one date's answer. False on an unusable date, on a snapshot with
    /// no leave-by in it (there is nothing to remember, and an empty answer
    /// must not overwrite a good one), and on a store that refuses.
    bool write(const QDate &date, const LeaveBySnapshot &snapshot,
               const LeaveByInputs &inputs);

    /// True and fills both outputs on a hit. False - with both left as they
    /// were - on a missing record, an unreadable store, a foreign engine
    /// version, a snapshot that is not an object, a snapshot with no
    /// has_leave_by key, or a null output pointer.
    bool read(const QDate &date, LeaveBySnapshot *outSnapshot,
              LeaveByInputs *outInputs) const;

private:
    DeviceStore m_store;
};
