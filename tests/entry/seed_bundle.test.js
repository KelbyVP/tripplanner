/**
 * Brief 03 PR4: seed Escape prompt bundle parity with cron/eval path.
 * Pure tests — no live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import {
  DAY_DEFS,
  ESCAPE_PARTY_KEYS,
  ESCAPE_PARTY_NATIONALITY,
  ESCAPE_RESERVATION,
} from "../fixtures/reference-trip-data.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const {
  loadPack,
  selectTripParty,
  buildTripPromptBundle,
  entryMetaConcernKey,
} = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))

const pack = loadPack()

const trip = {
  id: "escape1",
  scope_id: "scopeTrip",
  scope: "scopeTrip",
  start: "2026-09-26",
  end: "2026-10-12",
  reservation: ESCAPE_RESERVATION,
}

const scopes = [
  {
    id: "scopeTrip",
    members: ["userKelby", "userJill", "userClint", "userDawnell"],
    trip: "escape1",
  },
  { id: "scopeKelby", members: ["userKelby"], trip: "escape1" },
  { id: "scopeJill", members: ["userJill"], trip: "escape1" },
  { id: "scopeClint", members: ["userClint"], trip: "escape1" },
  { id: "scopeDawnell", members: ["userDawnell"], trip: "escape1" },
  { id: "scopeOut", members: ["userOut"], trip: null },
]

const travelersAll = [
  {
    id: "travKelby",
    user: "userKelby",
    scope_id: "scopeKelby",
    nationality: ESCAPE_PARTY_NATIONALITY,
  },
  {
    id: "travJill",
    user: "userJill",
    scope_id: "scopeJill",
    nationality: ESCAPE_PARTY_NATIONALITY,
  },
  {
    id: "travClint",
    user: "userClint",
    scope_id: "scopeClint",
  },
  {
    id: "travDawnell",
    user: "userDawnell",
    scope_id: "scopeDawnell",
  },
  {
    id: "travOut",
    user: "userOut",
    scope_id: "scopeOut",
    nationality: "US",
  },
]

const docsUS = [
  {
    id: "passKelby",
    kind: "passport",
    traveler_id: "travKelby",
    scope_id: "scopeKelby",
    expires_on: "2032-04-15",
    issued_on: "2022-04-15",
    issuing_country: "US",
  },
  {
    id: "passJill",
    kind: "passport",
    traveler_id: "travJill",
    scope_id: "scopeJill",
    expires_on: "2031-11-02",
    issued_on: "2021-11-02",
    issuing_country: "US",
  },
]

/** Mimic seed absolute Escape calendar prompts (keys only for filtering). */
function absolutePromptsFor(tripId) {
  return [
    {
      concern_key: `trip:${tripId}:final_payment`,
      deadline: "2026-07-15",
      remediation_days: 0,
      buffer_days: 0,
      title: "Final cruise payment (Escape)",
      module: "timeline",
    },
    {
      concern_key: `trip:${tripId}:dining`,
      deadline: "2026-05-29",
      remediation_days: 0,
      buffer_days: 0,
      title: "Specialty dining reservations (Escape)",
      module: "timeline",
    },
    {
      concern_key: `trip:${tripId}:excursions`,
      deadline: "2026-05-29",
      remediation_days: 0,
      buffer_days: 0,
      title: "Shore excursion booking (Escape)",
      module: "timeline",
    },
  ]
}

describe("brief03 pr4 seed bundle", () => {
  it("exports Escape party constants", () => {
    assert.deepEqual(ESCAPE_PARTY_KEYS, ["kelby", "jill"])
    assert.equal(ESCAPE_PARTY_NATIONALITY, "US")
    assert.equal(ESCAPE_RESERVATION, "65851725")
  })

  it("selectTripParty allowlist is Kelby+Jill; outsider excluded", () => {
    const party = selectTripParty(trip, travelersAll, scopes, {
      allowlistTravelerIds: ["travKelby", "travJill"],
    })
    const ids = party.map((t) => t.id).sort()
    assert.deepEqual(ids, ["travJill", "travKelby"])
    assert.ok(!party.some((t) => t.id === "travOut"))
    assert.ok(!party.some((t) => t.id === "travClint"))
  })

  it("outsider alone with empty allowlist match yields zero entry keys", () => {
    const party = selectTripParty(trip, travelersAll, scopes, {
      allowlistTravelerIds: ["travKelby", "travJill"],
    })
    const outsiderOnly = travelersAll.filter((t) => t.id === "travOut")
    const outParty = selectTripParty(trip, outsiderOnly, scopes, {
      allowlistTravelerIds: ["travKelby", "travJill"],
    })
    assert.equal(outParty.length, 0)
    const bundle = buildTripPromptBundle(trip, DAY_DEFS, outParty, docsUS, pack)
    assert.equal(
      bundle.filter((p) => String(p.concern_key).startsWith("entry:")).length,
      0
    )
    // Party bundle must not include outsider traveler ids in concern keys.
    const partyBundle = buildTripPromptBundle(trip, DAY_DEFS, party, docsUS, pack)
    for (const p of partyBundle) {
      assert.ok(!String(p.concern_key).includes("travOut"))
      assert.notEqual(p.traveler_id, "travOut")
    }
  })

  it("bundle emits canada/schengen/gibraltar/etias/ees + meta for US party", () => {
    const party = selectTripParty(trip, travelersAll, scopes, {
      allowlistTravelerIds: ["travKelby", "travJill"],
    })
    const partyDocs = docsUS.filter((d) =>
      party.some((t) => t.id === d.traveler_id)
    )
    const bundle = buildTripPromptBundle(
      trip,
      DAY_DEFS,
      party,
      partyDocs,
      pack
    )
    const keys = bundle.map((p) => p.concern_key)
    const joined = keys.join("\n")
    assert.match(joined, /:canada:/)
    assert.match(joined, /:schengen:etias:/)
    assert.match(joined, /:schengen:ees:/)
    assert.match(joined, /:gibraltar:/)
    assert.ok(
      keys.includes(
        entryMetaConcernKey("escape1", "pre_departure_verify", "system")
      )
    )
    // Absolute keys are NOT produced by the bundle.
    assert.ok(!keys.some((k) => k.endsWith(":final_payment")))
    assert.ok(!keys.some((k) => k.endsWith(":dining")))
    assert.ok(!keys.some((k) => k.endsWith(":excursions")))
  })

  it("meta pre_departure_verify has trip scope and subject system", () => {
    const party = selectTripParty(trip, travelersAll, scopes, {
      allowlistTravelerIds: ["travKelby", "travJill"],
    })
    const bundle = buildTripPromptBundle(trip, DAY_DEFS, party, docsUS, pack)
    const meta = bundle.find(
      (p) =>
        p.concern_key ===
        entryMetaConcernKey("escape1", "pre_departure_verify", "system")
    )
    assert.ok(meta)
    assert.equal(meta.traveler_id, null)
    assert.equal(meta.scope_id, "scopeTrip")
    assert.equal(meta.source, "entry")
    assert.equal(meta.module, "entry")
    assert.equal(meta.pack_version, pack.pack_version)
  })

  it("seed non-absolute concern keys equal bundle keys (set equality)", () => {
    const party = selectTripParty(trip, travelersAll, scopes, {
      allowlistTravelerIds: ["travKelby", "travJill"],
    })
    const partyDocs = docsUS.filter((d) =>
      party.some((t) => t.id === d.traveler_id)
    )
    const bundle = buildTripPromptBundle(
      trip,
      DAY_DEFS,
      party,
      partyDocs,
      pack
    )
    const absolute = absolutePromptsFor(trip.id)
    const absoluteKeys = new Set(absolute.map((p) => p.concern_key))
    const seedPrompts = absolute.concat(bundle)
    const nonAbsolute = seedPrompts.filter(
      (p) => !absoluteKeys.has(p.concern_key)
    )
    const nonAbsKeys = new Set(nonAbsolute.map((p) => p.concern_key))
    const bundleKeys = new Set(bundle.map((p) => p.concern_key))
    assert.deepEqual(
      [...nonAbsKeys].sort(),
      [...bundleKeys].sort(),
      "seed non-absolute keys must equal bundle keys"
    )
    // Every entry:/watch:/relative trip: key from bundle is in seed non-absolute.
    for (const k of bundleKeys) {
      assert.ok(nonAbsKeys.has(k), "missing from seed non-absolute: " + k)
      assert.ok(
        k.startsWith("entry:") ||
          k.startsWith("watch:") ||
          k.startsWith("trip:"),
        "unexpected key family: " + k
      )
    }
  })

  it("seed module source documents allowlist + shared bundle call", () => {
    const { readFileSync } = require("node:fs")
    const seedSrc = readFileSync(
      join(root, "tools/seed-escape-deadlines.mjs"),
      "utf8"
    )
    assert.match(seedSrc, /buildTripPromptBundle/)
    assert.match(seedSrc, /selectTripParty/)
    assert.match(seedSrc, /allowlistTravelerIds/)
    assert.match(seedSrc, /ESCAPE_PARTY_KEYS/)
    assert.match(seedSrc, /ESCAPE_RESERVATION/)
    assert.match(seedSrc, /absolutePrompts\.concat\(bundle\)/)
    assert.doesNotMatch(seedSrc, /buildRelativeTripPrompts/)
    assert.doesNotMatch(seedSrc, /buildPassportTripPrompts/)
    assert.doesNotMatch(
      seedSrc,
      /travelers:\s*\[\s*\]/,
      "must pass party travelers, not empty array"
    )
    // Major: never fall back to trips[0] when Escape reservation is missing.
    assert.doesNotMatch(seedSrc, /\|\|\s*trips\[0\]/)
    assert.match(seedSrc, /refusing trips\[0\] fallback/)
    assert.match(seedSrc, /process\.exit\(1\)/)
    // PB filter injection: use parameterized pb.filter, not raw interpolation.
    assert.match(seedSrc, /pb\.filter\(\s*["']concern_key = \{:k\}/)
    assert.doesNotMatch(
      seedSrc,
      /filter:\s*`concern_key = "\$\{notice\.concern_key\}"`/
    )
    // Ops docs: cron membership vs seed allowlist.
    assert.match(seedSrc, /membership-only selectTripParty/)
    assert.match(seedSrc, /ESCAPE_PARTY_KEYS allowlist/)
    // Past absolute deadlines: catch-up upserts intentional.
    assert.match(seedSrc, /catch-up/i)
    // FCM spam ops note near emit/seed path.
    assert.match(seedSrc, /push_tokens must stay disabled on :8091/)
  })
})
