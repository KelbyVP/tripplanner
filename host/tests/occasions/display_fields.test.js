/**
 * Brief 11 K9 - occasions.eyebrow and occasions.detail.
 *
 * The client cannot paint a value the row cannot carry. Brief 11's live diary
 * maps `eyebrow` and `detail` straight off the server row (K10), and the mapper
 * is forbidden from substituting a constant for either, so without these two
 * columns the live path would be strictly poorer than the fixture path and the
 * swap would delete product content.
 *
 * Both columns are OPTIONAL text the curator fills on the live instance. The
 * seed writes them empty and agents author neither (K6).
 *
 * Seam: migration -> collection schema -> a written row.
 *   expected  the schema declares both, and a row round-trips what the curator typed
 *   edge      a row that omits both comes back with two empty strings
 *   error     text past the declared max is refused, and the migration adds no
 *             collection, no autodate pair, and resolves nothing by generated id
 *
 * The schema half is derived by replaying host/pb_migrations (tests/schema), so it
 * fails the moment the migration stops declaring the fields - not when someone
 * remembers to update a hand-kept list.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { deriveCollectionFields } from "../schema/derive_fields.js"
import { repoRoot } from "../support/repo-root.js"
import {
  hasPb,
  authAdmin,
  createUser,
  createScope,
  createTrip,
  createDay,
  makeStamp,
  errStatus,
} from "../support/index.js"

const root = repoRoot()
const migrationPath = join(root, "host/pb_migrations/014_occasion_display_fields.js")

/** Read here, not in a test body: a missing migration must fail loudly. */
const migrationSrc = readFileSync(migrationPath, "utf8")

/**
 * The same file with every comment removed. The structural assertions below ask
 * what the migration DOES, and a doc comment that names `define()` or `addAt`
 * to say the file avoids them is prose, not a call.
 */
const migrationCode = migrationSrc
  .replace(/\/\*[\s\S]*?\*\//g, " ")
  .replace(/^[ \t]*\/\/.*$/gm, " ")

/** Declared maxima. The row below sits one character over each. */
const EYEBROW_MAX = 60
const DETAIL_MAX = 400

describe("014_occasion_display_fields declares the two K9 columns", () => {
  const { collections, migrationFiles } = deriveCollectionFields()
  const occasions = collections.get("occasions")

  it("occasions carries eyebrow and detail (expected)", () => {
    assert.ok(occasions, "no migration creates a collection named occasions")
    assert.ok(occasions.includes("eyebrow"), "occasions has no eyebrow field")
    assert.ok(occasions.includes("detail"), "occasions has no detail field")
  })

  it("keeps every field the collection already had (edge)", () => {
    for (const kept of [
      "id",
      "day",
      "kind",
      "start",
      "end",
      "dress_code",
      "exposure",
      "activity_level",
      "label",
      "scope",
      "created_by",
      "created",
      "updated",
    ]) {
      assert.ok(occasions.includes(kept), "014 dropped occasions." + kept)
    }
  })

  it("is the fourteenth migration and adds no collection (edge)", () => {
    assert.ok(
      migrationFiles.includes("014_occasion_display_fields.js"),
      "the migration is not in host/pb_migrations"
    )
    // K9: collection count unchanged. 012 is Phase 1 step 1.2 and 013 is Brief 12.
    assert.equal(migrationFiles.includes("013_ashore_window.js"), false)
    assert.doesNotMatch(migrationCode, /new Collection\(/)
    assert.doesNotMatch(migrationCode, /\bdefine\(/)
  })

  it("touches occasions only, by name, with fields.add (error)", () => {
    const resolved = [
      ...migrationCode.matchAll(/findCollectionByNameOrId\("([a-z_]+)"\)/g),
    ].map((m) => m[1])
    assert.deepEqual([...new Set(resolved)], ["occasions"])
    // A.4: never a generated id. 012's class of defect: never a positional add.
    assert.doesNotMatch(migrationCode, /pbc_/)
    assert.doesNotMatch(migrationCode, /addAt\(/)
    assert.ok(/fields\.add\(/.test(migrationCode))
  })

  it("hand-writes no autodate field (error)", () => {
    // define() and 001_access_spine.js own the created/updated pair. A
    // hand-written autodate is exactly what produced the caption defect.
    assert.doesNotMatch(migrationCode, /AutodateField/)
    assert.doesNotMatch(migrationCode, /name:\s*"(?:created|updated)"/)
  })

  it("declares both columns optional, so the curator may leave them empty (expected)", () => {
    assert.match(migrationCode, /name:\s*"eyebrow"/)
    assert.match(migrationCode, /name:\s*"detail"/)
    assert.doesNotMatch(migrationCode, /required:\s*true/)
  })
})

describe("occasions rows carry the two K9 columns", { skip: !hasPb }, () => {
  let pb
  let day
  let scope
  let owner

  before(async () => {
    pb = await authAdmin()
    const stamp = makeStamp()
    owner = await createUser(pb, {
      email: `occ-${stamp}@tripplanner.test`,
      displayName: "Occasion curator",
    })
    scope = await createScope(pb, {
      label: `occ-display-${stamp}`,
      members: [owner.id],
      editors: [owner.id],
      owners: [owner.id],
      enabled_modules: ["timeline"],
    })
    const trip = await createTrip(pb, {
      scope: scope.id,
      created_by: owner.id,
      type: "cruise",
      name: `Occasion Escape ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    await pb.collection("scopes").update(scope.id, { trip: trip.id })
    day = await createDay(pb, {
      scope: scope.id,
      created_by: owner.id,
      trip: trip.id,
      date: "2026-09-28",
      kind: "port",
      place_name: "Halifax",
      country: "Canada",
    })
  })

  const body = (extra) => ({
    scope: scope.id,
    created_by: owner.id,
    day: day.id,
    kind: "transit",
    label: "Return to ship",
    start: "15:00",
    end: "16:30",
    dress_code: "casual",
    ...extra,
  })

  it("round-trips what the curator typed (expected)", async () => {
    const written = await pb.collection("occasions").create(
      body({
        eyebrow: "DON'T MISS THE BOAT",
        detail: "Be back at the pier before all aboard.",
      })
    )
    const read = await pb.collection("occasions").getOne(written.id)
    assert.equal(read.eyebrow, "DON'T MISS THE BOAT")
    assert.equal(read.detail, "Be back at the pier before all aboard.")
  })

  it("comes back empty when the seed omits both (edge)", async () => {
    const written = await pb.collection("occasions").create(body({}))
    const read = await pb.collection("occasions").getOne(written.id)
    assert.equal(read.eyebrow, "")
    assert.equal(read.detail, "")
  })

  it("refuses text past the declared maximum (error)", async () => {
    await assert.rejects(
      () => pb.collection("occasions").create(body({ eyebrow: "x".repeat(EYEBROW_MAX + 1) })),
      (e) => errStatus(e) === 400
    )
    await assert.rejects(
      () => pb.collection("occasions").create(body({ detail: "y".repeat(DETAIL_MAX + 1) })),
      (e) => errStatus(e) === 400
    )
    // The boundary itself is legal.
    const edge = await pb.collection("occasions").create(
      body({ eyebrow: "x".repeat(EYEBROW_MAX), detail: "y".repeat(DETAIL_MAX) })
    )
    assert.equal(edge.eyebrow.length, EYEBROW_MAX)
    assert.equal(edge.detail.length, DETAIL_MAX)
  })
})
