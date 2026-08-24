#pragma once

#include "LeaveByEngine.h"

#include <QDate>
#include <QString>

/// Brief 13 K4: the last-good leave-by answer, one file per date.
///
/// THIS FILE IS AN INTERIM STORE. TDD 01 Phase 3 step 3.5 folds it into
/// LocalStoreRepository on SQLite, and this class retires at that step. Keep
/// every read and write behind the ViewModel so that swap changes no QML.
///
/// One file per date, <root>/yyyy-MM-dd.json, rather than DayIdentityCache's
/// one file for the whole calendar. Per-date keys are the reason a sea day
/// cannot inherit Halifax's answer: there is no row to fall through to, so a
/// miss is a miss (K14).
///
/// On disk: the snapshot, the inputs it came from, the engine version that
/// produced it, and the inputs hash. Every key named and typed, no untyped bag,
/// following the rule DayIdentityCache.cpp already states one screen over. What
/// is deliberately absent (K4): group rows, which belong to the repository; the
/// demo offset, which is a test lever that must not survive a restart; and any
/// notification id, which belongs to the notifier.
///
/// The version constant is the engine header's, read rather than restated -
/// tst_leave_by_engine pins it there, beside the rules it versions, and this
/// file must not spell it even in a comment. A snapshot written by a formula
/// this build no longer runs is a miss, not a paint.
///
/// The file write is JsonFileStore's, so an interrupted write leaves the
/// previous good answer intact. Neither call here throws.
class LeaveByCache
{
public:
    /// Tests pass a temp path. Production passes AppDataLocation + "/leaveby".
    ///
    /// An empty root is a store that never writes and never hits: a ViewModel
    /// built without one does no file I/O at all, rather than dropping files
    /// beside the working directory.
    explicit LeaveByCache(const QString &root);

    /// <root>/yyyy-MM-dd.json, absolute. Empty for an empty root or an unusable
    /// date, so no caller can be handed a path that names no day.
    QString filePath(const QDate &date) const;

    /// Writes one date's answer. False on an unusable date, on a snapshot with
    /// no leave-by in it (there is nothing to remember, and an empty answer
    /// must not overwrite a good one), and on any I/O failure.
    bool write(const QDate &date, const LeaveBySnapshot &snapshot,
               const LeaveByInputs &inputs);

    /// True and fills both outputs on a hit. False - with both left as they
    /// were - on a missing file, unreadable JSON, a foreign engine version, a
    /// snapshot that is not an object, a snapshot with no has_leave_by key, or
    /// a null output pointer.
    bool read(const QDate &date, LeaveBySnapshot *outSnapshot,
              LeaveByInputs *outInputs) const;

private:
    QString m_root;
};
