/**
 * Seam: migration 016 -> catalog -> dispatch, for `checkins` (Brief 14).
 *
 * The collection is read out of the REPLAYED migrations, never out of a live
 * server and never out of a hand-kept list, so what is asserted here is what
 * `host/pb_migrations/` actually declares.
 *
 * The load-bearing assertion is the negative one. K5's defence against a
 * position ever being stored is that no column exists to store it in: no
 * `lat`, no `lon`, no `coords`, no `line`, no `name`, no `ship_time`. The
 * request-body guard is a second line, and a second line only.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readFileSync, readdirSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { deriveCollectionFields } from "../schema/derive_fields.js"
import { stripJsComments } from "../../tools/lib/ops-deploy-list.mjs"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const { RULES } = require(join(hooksDir, "collection_rules.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const dispatch = require(join(hooksDir, "dispatch/after_write.js"))

const { collections, specs } = deriveCollectionFields()
const spec = specs.get("checkins")

/** Column names a position, a route line or a ship clock could hide in. */
const BANNED_COLUMNS = [
  "lat",
  "latitude",
  "lon",
  "lng",
  "longitude",
  "coords",
  "coordinates",
  "geo",
  "gps",
  "location",
  "position",
  "point",
  "line",
  "name",
  "ship_time",
]

describe("migration 016 declares checkins as T2", () => {
  it("the collection exists in the replayed migrations (expected)", () => {
    assert.ok(spec, "no `checkins` collection after replaying host/pb_migrations")
    assert.equal(spec.type, "base")
  })

  it("carries the T2 rule strings verbatim (expected)", () => {
    // T2 read to members, create by any member, update/delete by the author
    // only - which is what makes an append-only feed safe to list.
    assert.equal(spec.listRule, RULES.T2.listRule)
    assert.equal(spec.viewRule, RULES.T2.viewRule)
    assert.equal(spec.createRule, RULES.T2.createRule)
    assert.equal(spec.updateRule, RULES.T2.updateRule)
    assert.equal(spec.deleteRule, RULES.T2.deleteRule)
  })

  it("declares exactly six columns beside the autodate and sync pairs (expected, K5)", () => {
    // The K5 assertion is unchanged in substance: still no coordinate, no
    // route line, no name and no ship time, so a position cannot be stored.
    // `rev` and `contested_fields` join every SCOPED collection in migration
    // 020 (TDD 6.9, step 1.2 tail) - they are the sync spine, not check-in
    // columns, which is why they land at the end beside created/updated.
    assert.deepEqual(
      spec.fields.map((f) => f.name),
      [
        "scope",
        "created_by",
        "status",
        "slack_minutes",
        "trip",
        "day",
        "created",
        "updated",
        "rev",
        "contested_fields",
      ]
    )
    assert.deepEqual(collections.get("checkins"), [
      "contested_fields",
      "created",
      "created_by",
      "day",
      "id",
      "rev",
      "scope",
      "slack_minutes",
      "status",
      "trip",
      "updated",
    ])
  })

  it("types those columns as the brief describes them (expected, K5/K7/K8)", () => {
    const byName = new Map(spec.fields.map((f) => [f.name, f]))
    assert.equal(byName.get("status").type, "select")
    assert.equal(byName.get("status").required, true)
    assert.equal(byName.get("status").maxSelect, 1)
    // Array.from: the replay builds field specs inside a vm realm, so the raw
    // array has that realm's prototype and deepStrictEqual refuses it.
    assert.deepEqual(Array.from(byName.get("status").values), [
      "still_out",
      "heading_back",
      "at_pier",
      "stopped",
    ])
    // K8: a copy of the tap-time slack, and a missing one is legal.
    assert.equal(byName.get("slack_minutes").type, "number")
    assert.equal(byName.get("slack_minutes").required, false)
    assert.equal(byName.get("trip").type, "relation")
    assert.equal(byName.get("trip").required, true)
    assert.equal(byName.get("day").type, "relation")
    assert.equal(byName.get("day").required, false)
  })

  it("declares created and updated through define(), not by hand (expected)", () => {
    const byName = new Map(spec.fields.map((f) => [f.name, f]))
    assert.equal(byName.get("created").type, "autodate")
    assert.equal(byName.get("created").onCreate, true)
    assert.equal(byName.get("created").onUpdate, false)
    assert.equal(byName.get("updated").type, "autodate")
    // K5: age comes from PocketBase `created`, so a hand-written autodate pair
    // here would be the caption republish defect again.
    const src = stripJsComments(
      readFileSync(join(root, "host/pb_migrations/016_checkins.js"), "utf8")
    )
    assert.doesNotMatch(src, /autodate/)
  })

  it("has no column a position could be stored in (error, K5)", () => {
    const names = spec.fields.map((f) => String(f.name).toLowerCase())
    for (const banned of BANNED_COLUMNS) {
      assert.equal(
        names.includes(banned),
        false,
        "checkins declares a '" + banned + "' column; K5 forbids one"
      )
    }
    assert.equal(
      spec.fields.some((f) => f.type === "geoPoint"),
      false,
      "checkins declares a geoPoint field"
    )
  })

  it("indexes (trip, created) and (created_by, created), neither unique (expected, K6)", () => {
    assert.equal(spec.indexes.length, 2)
    const [byTrip, byAuthor] = spec.indexes
    assert.match(byTrip, /CREATE INDEX .* ON checkins \(trip, created\)/)
    assert.match(byAuthor, /CREATE INDEX .* ON checkins \(created_by, created\)/)
    for (const idx of spec.indexes) {
      // A unique index on (created_by, created) would refuse a second tap in
      // the same millisecond; append-only means never refusing an append.
      assert.doesNotMatch(idx, /UNIQUE/i, idx)
    }
  })
})

describe("checkins is wired as a catalog row, not a hook file", () => {
  it("is absent from PARENT_OF (expected, K3)", () => {
    // A check-in names its own scope. Copying scope down from `trip` would put
    // every check-in on Scope A whatever the client asked for.
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "checkins"),
      false
    )
  })

  it("names assertCheckinRefs in AFTER_WRITE, body elsewhere (expected)", () => {
    assert.equal(catalog.AFTER_WRITE.checkins, "assertCheckinRefs")
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
    assert.equal(typeof lib.assertCheckinRefs, "function")
    assert.equal(
      dispatch.resolveAfterWriteCheck("assertCheckinRefs"),
      lib.assertCheckinRefs,
      "the dispatch table must route to the one body, not to a copy"
    )
  })

  it("is not a subject of any derivation table (expected)", () => {
    for (const table of ["ARTWORK_OF", "CAPTION_OF", "WALK_OF"]) {
      assert.equal(
        Object.prototype.hasOwnProperty.call(catalog[table], "checkins"),
        false,
        "checkins is not an asset subject"
      )
    }
  })

  it("routes the body guard from a table too, not from a branch (expected)", () => {
    const bodyDispatch = require(join(hooksDir, "dispatch/request_body.js"))
    assert.equal(catalog.REQUEST_BODY.checkins, "decideCheckinBody")
    const lib = require(join(hooksDir, "shared/checkin_lib.js"))
    assert.equal(
      bodyDispatch.resolveRequestBodyCheck("decideCheckinBody"),
      lib.decideCheckinBody
    )
    // denorm.pb.js must not learn the name of a feature collection.
    const denorm = readFileSync(join(hooksDir, "denorm.pb.js"), "utf8")
    assert.doesNotMatch(denorm, /checkins/)
  })

  it("declares no top-level helper in any wired half (error)", () => {
    // PocketBase runs each hook handler in its own runtime, so a function
    // declared at a .pb.js module's top level is simply not defined when the
    // handler executes and EVERY write in the instance answers a generic 400.
    // Factoring the shared request preamble into `function requestGate(e)` in
    // denorm.pb.js did exactly that; a Node-loaded unit test cannot see it,
    // because in Node the closure works. The shared code belongs in a module
    // the handler requires.
    for (const name of readdirSync(hooksDir).filter((n) => n.endsWith(".pb.js"))) {
      const body = stripJsComments(readFileSync(join(hooksDir, name), "utf8"))
      assert.equal(
        /^(?:function\s+\w+\s*\(|(?:var|let|const)\s+\w+\s*=\s*(?:function|\())/m.test(body),
        false,
        name + " declares a top-level helper; a hook handler cannot see one"
      )
    }
  })

  it("adds no checkin.pb.js (expected, I3)", () => {
    assert.equal(
      existsSync(join(hooksDir, "checkin.pb.js")),
      false,
      "checkin.pb.js is a fourth copy of the artwork/caption request-path hook"
    )
  })

  it("ships both new hook files to production (expected)", () => {
    const ops = readFileSync(join(root, "host/tools/ops-occasions-artwork.ps1"), "utf8")
    for (const name of ["shared/checkin_lib.js", "dispatch/request_body.js"]) {
      assert.match(ops, new RegExp('"' + name.replace("/", "\\/") + '"'), name)
    }
  })
})

describe("checkin_lib holds no database call (invariant I4)", () => {
  // Comments first: the file's own header explains what the WIRED half does
  // with `app.save()`, and a guard that reads prose fails on the explanation
  // rather than on the code.
  const src = stripJsComments(readFileSync(join(hooksDir, "shared/checkin_lib.js"), "utf8"))

  it("names no PocketBase read (expected)", () => {
    assert.doesNotMatch(src, /findRecord/)
    assert.doesNotMatch(src, /findFirstRecord/)
    assert.doesNotMatch(src, /findAllRecords/)
    assert.doesNotMatch(src, /dao\b/)
  })

  it("calls nothing on `app` (expected)", () => {
    assert.doesNotMatch(src, /\bapp\s*\./)
    assert.doesNotMatch(src, /\$app\b/)
    // The status list is the vocabulary pack. That require is data, not a
    // database, and it is the only require this file may hold.
    const requires = src.match(/require\([^)]*\)/g) || []
    assert.deepEqual(requires, ['require("../vocabulary_pack.js")'])
  })
})
