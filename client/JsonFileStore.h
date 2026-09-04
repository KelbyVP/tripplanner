#pragma once

#include <QJsonObject>
#include <QString>

/// Brief 13 PR 5, finding F2. One atomic JSON file write, for every last-good
/// store on this client.
///
/// Why it exists rather than a second cache body: DayIdentityCache used to open
/// its destination with QIODevice::Truncate and write into it, so a process
/// killed mid-write left a truncated file that read() then missed - and "last
/// good must never blank a painted line" (DayIdentityCache.h) failed at exactly
/// the moment it matters. The server had already fixed that same defect once,
/// by routing both export twins through writeJsonAtomic. Copying the truncating
/// shape into LeaveByCache would have been the second copy of a known bug, so
/// both caches call this instead and neither owns a file body of its own.
///
/// Neither call throws. Every failure is false, and a failure never touches the
/// destination that is already on disk.
///
/// TDD 01 Phase 5 step 5.1 moved the tmp-then-rename itself to
/// kvp-shared/core-kernel (`kvp::WriteFileAtomic`), because `store`'s
/// FileRecordStore needs the same write and a second copy of this exact shape
/// is what the comment above is about. What stays here is the JSON half.
namespace JsonFileStore {

/// The scratch file write() fills before it commits: <path> + ".tmp".
///
/// Public because it is part of the contract, not an accessor with no reader:
/// write() commits from it and read() recovers it, and a caller that wants to
/// prove a write left nothing behind needs the same name rather than a second
/// spelling of the suffix.
QString tempPathFor(const QString &path);

/// Writes `body` to the scratch file, then moves it onto `path`. The parent
/// directory is created if it is missing. False on a directory that cannot be
/// made, a scratch file that cannot be opened or written, or a commit that
/// cannot land - and in every one of those cases whatever was at `path` before
/// is still there, byte for byte.
bool write(const QString &path, const QJsonObject &body);

/// Same tmp-then-rename commit as write(QJsonObject). Any non-empty payload
/// (JSON or media). Empty bytes are refused and never committed, so a caller
/// cannot replace last-good with nothing. Does not parse.
bool writeBytes(const QString &path, const QByteArray &bytes);

/// True and fills *out on a hit. False - a miss, with *out untouched - on a
/// missing file, on bytes that are not JSON, on JSON that is not an object, and
/// on a null `out`.
///
/// A destination that is absent - and only an absent one - falls back to the
/// scratch file. That covers the one instant a rename cannot make atomic on its
/// own: a process killed between removing the old destination and moving the
/// new file onto its name has a complete scratch file and no destination, and
/// recovering it is the difference between last-good surviving and last-good
/// blanking. Something unreadable sitting on the destination name is a miss,
/// never a licence to serve a stale scratch file underneath it.
bool read(const QString &path, QJsonObject *out);

} // namespace JsonFileStore
