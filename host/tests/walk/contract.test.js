/**
 * Seam: WALK_DESCRIPTOR -> pipeline/contract.js, against the schema
 * `host/pb_migrations/` actually builds.
 *
 * Walk minutes are the THIRD asset type on the derivation engine, so the whole
 * cost of adding one is a descriptor plus a catalog row (invariant I3). The
 * descriptor is a promise about the `walks` collection; every failure below is
 * a BOOT failure on :8091 rather than a review miss, which is the shape the
 * caption autodate defect took: the promise lived in one file, the schema in
 * another, and nothing compared them.
 *
 * The schema here is REPLAYED from the migrations, not hand-listed, so 015 and
 * the descriptor cannot drift apart quietly.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { deriveCollectionFields } from "../schema/derive_fields.js"
import { assertRowShape } from "../schema/row_shape.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const contract = require(join(hooksDir, "pipeline/contract.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))
const rules = require(join(hooksDir, "collection_rules.js"))

const { collections, migrationFiles } = deriveCollectionFields()
const WALK_FIELDS = collections.get("walks")
const MIGRATION = readFileSync(join(root, "host/pb_migrations/015_walks.js"), "utf8")

function schemaOf(name) {
  return collections.get(name) || null
}

function clone(value) {
  return JSON.parse(JSON.stringify(value))
}

const D = descriptors.WALK_DESCRIPTOR

describe("the walk descriptor is a promise the migrations keep", () => {
  it("passes against the replayed schema and promises the autodate pair (expected)", () => {
    assert.equal(contract.assertAgainstSchema(D, schemaOf), true)
    for (const stamp of rules.TIMESTAMPS.map((f) => f.name)) {
      assert.ok(
        D.requires.asset.includes(stamp),
        "requires.asset must promise the autodate field " + stamp
      )
    }
  })

  it("is wired, not merely authored (expected)", () => {
    assert.ok(descriptors.ALL.includes(D), "WALK_DESCRIPTOR is not in ALL")
    assert.ok(descriptors.ENQUEUE.includes(D), "WALK_DESCRIPTOR is not in ENQUEUE")
    assert.equal(D.collection, "walks")
    assert.equal(D.catalogTable, "WALK_OF")
    assert.equal(D.role, "ashore")
    assert.equal(D.logTag, "walk")
  })

  it("carries the partition and the sort keys in both directions (edge)", () => {
    assert.equal(D.partitionField, "trip")
    assert.ok(D.requires.asset.includes("trip"))
    assert.ok(D.requires.subject.includes("trip"))
    for (const name of D.requiredValues) {
      assert.ok(
        D.requires.subject.includes(name),
        "requiredValues names " + name + ", which requires.subject does not"
      )
    }
    // all_aboard is the fourth name, and it is what excludes embark and
    // disembark: both carry a country, so `country` never separated them from
    // a shore stop. ASHORE_NONE leaves all_aboard "" on every day nobody goes
    // ashore on, so the truthiness gate does the whole job and the engine
    // still never reads `kind`.
    assert.deepEqual(D.requiredValues, ["trip", "place_name", "country", "all_aboard"])
    for (const key of [D.order.key, D.publishOrder.key]) {
      assert.ok(D.requires.asset.includes(key), key + " is not in requires.asset")
    }
    assert.equal(D.order.tiebreak, "id")
    assert.equal(D.publishOrder.tiebreak, "id")
  })

  it("carries the trip on the live row so the partition can be read (edge)", () => {
    // liveQuery narrows on subject_key and role only; the trip partition is
    // applied in JS by coalesce.matches, which reads it off the thin row. A
    // rowFields list without `trip` would silently treat another trip's walk
    // row as this trip's duplicate.
    assert.ok(D.rowFields.includes("trip"), "rowFields must carry the partition")
    assert.equal(D.liveQuery, "all")
  })

  it("a stamped field the migration does not create is a boot failure (error)", () => {
    const renamed = clone(D)
    renamed.stampFields = renamed.stampFields.concat(["walk_minutes"])
    assert.throws(
      () => contract.assertAgainstSchema(renamed, schemaOf),
      /walks has no stamped field 'walk_minutes'/
    )
    const required = clone(D)
    required.requires.asset = required.requires.asset.concat(["taxi_minutes"])
    assert.throws(
      () => contract.assertAgainstSchema(required, schemaOf),
      /walks has no field 'taxi_minutes'/
    )
  })

  it("skip-if-live refuses a last-good list (error)", () => {
    const lastGood = clone(D)
    lastGood.lastGoodStatuses = ["approved"]
    assert.throws(
      () => contract.assertAgainstSchema(lastGood, schemaOf),
      /skip-if-live treats last-good as live/
    )
    assert.deepEqual(D.lastGoodStatuses, [])
    assert.equal(D.coalescePolicy, "skip-if-live")
  })

  it("dropping an autodate promise fails even when every other slot is legal (boundary)", () => {
    for (const stamp of rules.TIMESTAMPS.map((f) => f.name)) {
      const without = clone(D)
      without.requires.asset = without.requires.asset.filter((n) => n !== stamp)
      without.order = { key: "id", tiebreak: "id", direction: "asc" }
      without.publishOrder = { key: "id", tiebreak: "id", direction: "desc" }
      without.requires.asset.push("id")
      assert.throws(
        () => contract.assertAgainstSchema(without, schemaOf),
        new RegExp("autodate field '" + stamp + "'")
      )
    }
  })
})

describe("015_walks.js builds what the descriptor promises", () => {
  it("declares every payload field plus the four define() gives it (expected)", () => {
    assert.ok(WALK_FIELDS, "no migration creates a collection named walks")
    for (const name of [
      "id",
      "scope",
      "created_by",
      "created",
      "updated",
      "subject_collection",
      "subject_id",
      "subject_key",
      "role",
      "trip",
      "place_name",
      "country",
      "status",
      "walk_min",
      "taxi_min",
      "port_agent",
      "basis",
      "prompt",
      "prompt_source",
      "prompt_hash",
      "prompt_version",
      "method_version",
      "provider_id",
      "model_id",
      "seed",
      "params_json",
      "attempt",
      "supersedes",
      "error",
      "review_note",
      "lease_expires",
      "lease_token",
      "bundle_key",
    ]) {
      assert.ok(WALK_FIELDS.includes(name), "walks has no field " + name)
    }
    assert.ok(migrationFiles.includes("015_walks.js"))
  })

  it("keeps approved inside the partial unique index (edge)", () => {
    // Artwork's shape, not caption's. skip-if-live has no
    // last-good-beside-a-refresh case, so an approved row still holds the key.
    const match = /CREATE UNIQUE INDEX idx_walks_pending ON walks \(([^)]*)\) WHERE ([^"]*)/.exec(
      MIGRATION
    )
    assert.ok(match, "015 does not declare idx_walks_pending")
    assert.equal(match[1].replace(/\s+/g, " ").trim(), "trip, subject_key, role")
    const excluded = [...match[2].matchAll(/status != '([a-z]+)'/g)].map((m) => m[1]).sort()
    assert.deepEqual(excluded, ["failed", "published", "rejected", "superseded"])
  })

  it("goes through define(), never a raw collection create (boundary)", () => {
    // define() prepends scope + created_by and appends timestampFields(), so a
    // hand-built collection is how the autodate pair went missing once already.
    assert.match(MIGRATION, /define\(app, users, scopes, "walks", "T1"/)
    assert.doesNotMatch(MIGRATION, /new Collection/)
    assert.doesNotMatch(MIGRATION, /addAt\(/)
    assert.doesNotMatch(MIGRATION, /"autodate"/)
    assert.doesNotMatch(MIGRATION, /pbc_/)
  })

  it("T1 rules, so a derived artifact stays inside its scope (boundary)", () => {
    // T5 is unscoped (collection_rules.js RULES.T5 is five nulls), which would
    // strip the scope and created_by the engine always writes and put a derived
    // artifact outside scope - invariant I6.
    assert.doesNotMatch(MIGRATION, /"T5"/)
    assert.equal(rules.RULES.T1.listRule.includes("scope.members.id ?="), true)
  })

  it("a fixture cannot invent a walks field (error)", () => {
    assert.throws(
      () => assertRowShape("walks", { id: "w1", walk_minutes: 18 }),
      /fixture invents field\(s\) \[walk_minutes\] on a 'walks' row/
    )
    assert.doesNotThrow(() =>
      assertRowShape("walks", { id: "w1", walk_min: 18, taxi_min: 8, status: "requested" })
    )
  })
})
