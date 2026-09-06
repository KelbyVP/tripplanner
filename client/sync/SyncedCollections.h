#pragma once

#include <kvp/sync/registry.h>

#include <QJsonObject>
#include <QString>
#include <QStringList>

/// TDD 01 Phase 3 step 3.6. The pack that says which collections a device may
/// push, turned into the shared library's registry.
///
/// The set itself is DISCOVERED on the server - migration 020_phase1_schema.js
/// calls it "every define() collection with a scope relation" - and
/// `kit/data/sync_collections/packs/` is the twinned pack that carries it here
/// with a natural key per row. Hand-declaring any of that in C++ would make a
/// second author of it, which is why this file parses rather than lists:
/// `host/tests/schema/synced_collections_twin.test.js` holds the pack to the
/// schema in both directions, so what this reads has already been checked
/// against the migrations that made it.
///
/// Fail-closed twice over. A row the pack gets wrong is REFUSED with its reason
/// rather than declared in some partial form, and a collection nothing declares
/// does not sync at all - so a row cannot leave the device because somebody
/// forgot a branch.
namespace SyncedCollections {

/// The registry the pack describes.
///
/// @param pack   The parsed pack object (`syncs`, `not_yet`, `pack_version`).
/// @param refusals When given, every reason a row was not declared, one
///                 sentence each. Empty means every row was taken.
kvp::sync::CollectionRegistry fromPack(const QJsonObject &pack, QStringList *refusals = nullptr);

/// The registry of the pack this build SHIPS (I-2).
///
/// `fromPack` needs the pack, and a device has no source tree to read it out
/// of, so the same file is compiled in as a Qt resource - the idiom the walk
/// manifest, the captions manifest and the fixture already use. The resource
/// is the pack file itself rather than a hand-written C++ edition of it, so
/// there is nothing to keep in step: `sync-synced-collections.mjs` and
/// `synced_collections_twin.test.js` gate the one file both sides read.
///
/// Parsed once. The pack is immutable curated data and this is called on every
/// write the queue takes.
///
/// An empty registry is the answer when the resource is missing or unreadable,
/// and it is fail-closed: a collection nothing declares does not leave the
/// device, so a build that lost the pack writes nothing rather than writing
/// blind.
kvp::sync::CollectionRegistry shipped();

/// The policy word the pack uses, as the library's enum. `remote-envelope-wins`
/// is Health Tracker's; TripPlanner's rows all take `preserve-every-version`,
/// because product-spec 13.2 forbids a winner. An unknown word is no policy at
/// all rather than a default, so a typo cannot silently pick one.
bool policyFromName(const QString &name, kvp::sync::ConflictPolicyKind *out);

} // namespace SyncedCollections
