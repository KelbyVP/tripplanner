/**
 * Seam: WALK_OF -> pipeline/contract.assertCatalogTable (boot).
 *
 * A third catalog table, not a second role on ARTWORK_OF: assertCatalogTable
 * validates `spec[descriptor.packField]` against `pack[descriptor.packBucket]`,
 * so a walk descriptor pointing at ARTWORK_OF would demand that every artwork
 * row also name a walk method. One object literal is the cheaper and the
 * honest shape.
 *
 * The subject is `days`, keyed on ["country", "place_name"] - the identical key
 * ARTWORK_OF.days already uses. `places` is referenced by zero hooks and zero
 * tools, so making it the subject would mean seeding a second entity first.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { deriveCollectionFields } from "../schema/derive_fields.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const contract = require(join(hooksDir, "pipeline/contract.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const pack = require(join(hooksDir, "walk_method_pack.js"))

const { collections } = deriveCollectionFields()

function schemaOf(name) {
  return collections.get(name) || null
}

function clone(value) {
  return JSON.parse(JSON.stringify(value))
}

const D = descriptors.WALK_DESCRIPTOR
const TABLE = catalog.WALK_OF

describe("WALK_OF is a catalog row, not a hook file", () => {
  it("passes assertCatalogTable against the replayed schema (expected)", () => {
    assert.equal(contract.assertCatalogTable(D, TABLE, schemaOf, pack), true)
    assert.deepEqual(Object.keys(TABLE), ["days"])
    assert.ok(TABLE.days.roles.includes("ashore"))
    assert.ok(pack.methods[TABLE.days.method], "the method does not resolve in the pack")
    assert.deepEqual(TABLE.days.subjectKey, catalog.ARTWORK_OF.days.subjectKey)
  })

  it("dirtyOn is a third list, not the facts list (expected)", () => {
    // Defaulting dirtyOn to facts is what would re-enqueue on every day write:
    // a Brief 12 ashore-time edit or a date fix would re-dirty a walk row whose
    // port has not moved.
    assert.deepEqual(TABLE.days.dirtyOn, ["country", "place_name"])
    assert.notDeepEqual(TABLE.days.dirtyOn, TABLE.days.facts)
    assert.ok(Array.isArray(TABLE.days.dirtyOn) && TABLE.days.dirtyOn.length > 0)
  })

  it("project carries every required value and the partition (edge)", () => {
    for (const name of D.requiredValues) {
      assert.ok(TABLE.days.project.includes(name), "project does not carry " + name)
      const missing = clone(TABLE)
      missing.days.project = missing.days.project.filter((n) => n !== name)
      assert.throws(
        () => contract.assertCatalogTable(D, missing, schemaOf, pack),
        new RegExp("project must carry the required value '" + name + "'")
      )
    }
    const noPartition = clone(TABLE)
    noPartition.days.project = noPartition.days.project.filter((n) => n !== D.partitionField)
    noPartition.days.requiredValuesUnused = undefined
    assert.throws(
      () => contract.assertCatalogTable(D, noPartition, schemaOf, pack),
      /project must carry (the required value 'trip'|the partition 'trip')/
    )
  })

  it("an unknown method and an absent parent key are boot failures (error)", () => {
    const badMethod = clone(TABLE)
    badMethod.days.method = "no-such-method"
    assert.throws(
      () => contract.assertCatalogTable(D, badMethod, schemaOf, pack),
      /unknown method no-such-method/
    )
    const noParent = clone(TABLE)
    delete noParent.days.parent
    assert.throws(
      () => contract.assertCatalogTable(D, noParent, schemaOf, pack),
      /parent is required \(use null\)/
    )
    assert.equal(TABLE.days.parent, null)
  })

  it("a subject context needs no sources, and an empty table is refused (boundary)", () => {
    assert.deepEqual(TABLE.days.sources, [])
    assert.deepEqual(TABLE.days.dirtySignals, [])
    assert.equal(D.contextShape, "subject")
    assert.throws(
      () => contract.assertCatalogTable(D, {}, schemaOf, pack),
      /WALK_OF is empty/
    )
  })

  it("the after-write check is named in the catalog, with its body elsewhere (expected)", () => {
    assert.equal(catalog.AFTER_WRITE.walks, "assertWalkSubjectScope")
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
    assert.equal(typeof lib.assertWalkSubjectScope, "function")
  })

  it("no walk.pb.js: a third copy of the request-path hook (expected, I3)", () => {
    // artwork.pb.js and caption.pb.js are per-asset request-path hooks
    // (onRecordCreateRequest / onRecordUpdateRequest). A third would be a third
    // hand copy of that shape and nothing gates it: jscpd may or may not reach
    // it, and twin_parity reads .mjs only. Walk rows are written by the engine
    // (derive.pb.js) and by superuser tools; no client code creates one, and T1
    // already gives read to scope members and write to scope editors.
    const { existsSync } = require("node:fs")
    assert.equal(
      existsSync(join(hooksDir, "walk.pb.js")),
      false,
      "walk.pb.js is a third copy of the artwork/caption request-path hook"
    )
  })
})
