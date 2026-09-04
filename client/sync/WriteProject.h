#pragma once

#include "ITripRepository.h"

#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <optional>

/// TDD 01 Phase 3 step 3.6. The projection that reads `rev` off the wire.
///
/// Section 6.9 merges three ways, so a push envelope carries `base_rev` - the
/// revision the writer last saw on the row - and the value each field was
/// changed FROM as well as to. Nothing on the client read either one: every
/// `FieldWrite` in the tree was built by hand, which meant a caller could send
/// a new value with no base and no rev and the server could only overwrite,
/// which product-spec 13.2 forbids.
///
/// This is the one place a wire row becomes a write. Handing the whole row in
/// rather than three loose arguments is the point: a caller cannot supply the
/// new value and forget what it was changed from, because it never states the
/// old one at all.
namespace WriteProject {

/// The `rev` the server stamped on one wire row.
///
/// Absent, null, non-numeric, non-integral or negative yields nullopt. **Zero
/// does not.** Migration `020_phase1_schema.js` creates `rev` as an optional
/// number, so a row the server has never merged really carries 0, and
/// `sync_lib.nextRev` makes the first push 1. nullopt therefore means one
/// thing only - this build never read a rev for this row - and that is the
/// case a writer must never send, because `sync_lib.decideField` calls
/// `base_rev == server_rev` SEQUENTIAL and would apply a write whose author
/// had seen nothing.
///
/// The width is the library's: `kvp::sync::PushEnvelope::baseRev` is an int, so
/// a value this build could not put on the wire reads as no rev rather than as
/// a truncated one, which would name some other row's revision.
std::optional<int> readRev(const QJsonObject &row);

/// One field change against a wire row, ready to queue.
///
/// `uuid` is the row's `id`, because `routes_lib.pushOne` resolves an envelope
/// with `findRecordById(collection, envelope.uuid)` - the natural keys in
/// `kit/data/sync_collections/packs/` say when two rows are the same row, not
/// how the route addresses one.
///
/// A row with no id, or no readable rev, yields a write that carries neither -
/// deliberately, so the refusal happens once, in `WriteQueue::enqueue`, rather
/// than here and there again.
FieldWrite writeFor(const QString &collection,
                    const QJsonObject &row,
                    const QString &field,
                    const QJsonValue &value);

} // namespace WriteProject
