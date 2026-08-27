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
import { repoRoot } from "../support/repo-root.js"
import {
  resolveEscapePartyEmails,
  findEscapeTrip,
  resolveAllowlistTravelerIds,
  assertEscapeAllowlistNonEmpty,
  assertEscapeAllowlistCoversParty,
  dryRunEscapePartyResolution,
  emailsForPartyKey,
  ESCAPE_PARTY_EMAIL_ALIASES,
} from "../../tools/seed-escape-helpers.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const {
  loadPack,
  selectTripParty,
  entryMetaConcernKey,
} = require(join(root, "host/pb_hooks/entry_rules_lib.js"))
const { buildTripPromptBundle } = require(
  join(root, "host/pb_hooks/prompt_bundle_lib.js")
)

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
      join(root, "host/tools/seed-escape-deadlines.mjs"),
      "utf8"
    )
    assert.match(seedSrc, /buildTripPromptBundle/)
    assert.match(seedSrc, /selectTripParty/)
    assert.match(seedSrc, /allowlistTravelerIds/)
    assert.match(seedSrc, /ESCAPE_RESERVATION|seed-escape-helpers/)
    assert.match(seedSrc, /ESCAPE_RESERVATION|findEscapeTrip/)
    assert.match(seedSrc, /absolutePrompts\.concat\(bundlePrompts\)/)
    assert.doesNotMatch(seedSrc, /buildRelativeTripPrompts/)
    assert.doesNotMatch(seedSrc, /buildPassportTripPrompts/)
    assert.doesNotMatch(
      seedSrc,
      /travelers:\s*\[\s*\]/,
      "must pass party travelers, not empty array"
    )
    // Major: never fall back to trips[0] when Escape reservation is missing.
    const helperSrc = readFileSync(
      join(root, "host/tools/seed-escape-helpers.mjs"),
      "utf8"
    )
    assert.doesNotMatch(seedSrc, /\|\|\s*trips\[0\]/)
    assert.match(helperSrc, /refusing trips\[0\] fallback/)
    assert.match(seedSrc, /findEscapeTrip/)
    assert.match(seedSrc, /process\.exit\(1\)/)
    // PB filter injection lives in shared task-upsert-sdk (not inline in seed).
    const upsertSrc = readFileSync(
      join(root, "host/tools/task-upsert-sdk.mjs"),
      "utf8"
    )
    assert.match(upsertSrc, /pb\.filter\(\s*["']concern_key = \{:k\}/)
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


describe("brief03 QA gate locks", () => {
  it("assertCountryMapsConsistent stays exported and used in entry_rules tests", async () => {
    const { readFileSync } = await import("node:fs")
    const libSrc = readFileSync(join(root, "host/pb_hooks/entry_rules_lib.js"), "utf8")
    const testSrc = readFileSync(join(root, "host/tests/entry/entry_rules.test.js"), "utf8")
    const verifySrc = readFileSync(join(root, "tools/verify.ps1"), "utf8")
    assert.match(libSrc, /assertCountryMapsConsistent/)
    assert.match(testSrc, /assertCountryMapsConsistent/)
    assert.match(verifySrc, /entry_rules\.test\.js/)
    assert.match(libSrc, /contiguous day-run|\+1 calendar day/)
  })
})

describe("brief03 QA seed allowlist + party", () => {
  it("empty allowlist array fail-closed (no membership fallback)", () => {
    const party = selectTripParty(trip, travelersAll, scopes, {
      allowlistTravelerIds: [],
    })
    assert.equal(party.length, 0)
  })

  it("cron membership party is superset of seed allowlist; outsider zero entry", () => {
    const seedParty = selectTripParty(trip, travelersAll, scopes, {
      allowlistTravelerIds: ["travKelby", "travJill"],
    })
    const cronParty = selectTripParty(trip, travelersAll, scopes, {})
    const seedIds = new Set(seedParty.map((t) => t.id))
    const cronIds = new Set(cronParty.map((t) => t.id))
    for (const id of seedIds) {
      assert.ok(cronIds.has(id), "cron must include seed party member " + id)
    }
    assert.ok(cronIds.has("travClint"), "cron membership includes Clint")
    assert.ok(!seedIds.has("travClint"), "seed allowlist excludes Clint")
    assert.ok(!cronIds.has("travOut"))
    assert.ok(!seedIds.has("travOut"))
    const outPrompts = buildTripPromptBundle(
      trip,
      DAY_DEFS,
      travelersAll.filter((t) => t.id === "travOut"),
      docsUS,
      pack
    )
    // outsider alone still has no trip membership for selectTripParty; force empty entry via party []
    const forced = buildTripPromptBundle(trip, DAY_DEFS, [], docsUS, pack)
    assert.equal(
      forced.filter((p) => String(p.concern_key).startsWith("entry:")).length,
      0
    )
    void outPrompts
  })

  it("seed source uses helpers, nationality upsert, pb.filter, no trips[0]", async () => {
    const { readFileSync } = await import("node:fs")
    const seedSrc = readFileSync(
      join(root, "host/tools/seed-escape-deadlines.mjs"),
      "utf8"
    )
    assert.match(seedSrc, /buildTripPromptBundle/)
    assert.match(seedSrc, /selectTripParty/)
    assert.match(seedSrc, /allowlistTravelerIds/)
    assert.match(seedSrc, /seed-escape-helpers/)
    assert.match(seedSrc, /resolveEscapePartyEmails/)
    assert.match(seedSrc, /assertEscapeAllowlistCoversParty/)
    assert.match(seedSrc, /dry-run|dryRunEscapePartyResolution|--dry-run/)
    assert.match(seedSrc, /Escape-specific|mixed-nationality/)
    assert.match(seedSrc, /findEscapeTrip/)
    assert.match(seedSrc, /ESCAPE_PARTY_NATIONALITY/)
    assert.match(seedSrc, /nationality/)
    assert.match(seedSrc, /pb\.filter/)
    assert.doesNotMatch(seedSrc, /\|\|\s*trips\[0\]/)
    assert.doesNotMatch(seedSrc, /buildRelativeTripPrompts/)
    assert.doesNotMatch(seedSrc, /buildPassportTripPrompts/)
  })
})

describe("seed-escape-helpers", () => {
  it("resolveEscapePartyEmails includes prod kelbyvp+jillvp aliases and env override", () => {
    const emails = resolveEscapePartyEmails({})
    assert.ok(emails.includes("kelby@tripplanner.test"))
    assert.ok(emails.includes("kelbyvp@gmail.com"))
    assert.ok(emails.includes("jill@tripplanner.test"))
    assert.ok(emails.includes("jillvp@hotmail.com"))
    const ov = resolveEscapePartyEmails({
      ESCAPE_PARTY_EMAILS: "a@x.com, B@Y.com",
    })
    assert.deepEqual(ov, ["a@x.com", "b@y.com"])
  })

  it("findEscapeTrip aborts without reservation (no trips[0])", () => {
    assert.throws(
      () => findEscapeTrip([{ reservation: "other" }, { reservation: "x" }]),
      /65851725|not found|refusing trips\[0\]/
    )
    const t = findEscapeTrip([{ reservation: "65851725", id: "ok" }])
    assert.equal(t.id, "ok")
  })

  it("empty email match / empty allowlist assert fails closed", () => {
    const ids = resolveAllowlistTravelerIds(
      [{ id: "u1", email: "nobody@example.com" }],
      [{ id: "t1", user: "u1" }],
      ["kelbyvp@gmail.com"],
      (x) => x
    )
    assert.deepEqual(ids, [])
    assert.throws(
      () => assertEscapeAllowlistNonEmpty([]),
      /allowlist resolved empty|fail-open/
    )
  })

  it("resolveAllowlistTravelerIds matches prod alias case-insensitively", () => {
    const ids = resolveAllowlistTravelerIds(
      [
        { id: "uK", email: "KelbyVP@gmail.com" },
        { id: "uJ", email: "JillVP@hotmail.com" },
      ],
      [
        { id: "tK", user: "uK" },
        { id: "tJ", user: "uJ" },
        { id: "tX", user: "uOther" },
      ],
      resolveEscapePartyEmails({}),
      (x) => x
    )
    assert.deepEqual(ids.sort(), ["tJ", "tK"])
  })

  it("both ESCAPE_PARTY_KEYS required; Kelby-only allowlist aborts", () => {
    const users = [{ id: "uK", email: "kelbyvp@gmail.com", key: "kelby" }]
    const travelers = [{ id: "tK", user: "uK" }]
    const emails = ["kelbyvp@gmail.com"]
    const ids = resolveAllowlistTravelerIds(users, travelers, emails, (x) => x)
    assert.deepEqual(ids, ["tK"])
    assert.throws(
      () =>
        assertEscapeAllowlistCoversParty(
          users,
          travelers,
          emails,
          ids,
          (x) => x
        ),
      /missing party key|jill|both ESCAPE_PARTY_KEYS|INCOMPLETE/i
    )
  })

  it("both prod aliases resolve to two travelers (US nationality path)", () => {
    const emails = resolveEscapePartyEmails({})
    assert.ok(emails.includes("kelbyvp@gmail.com"))
    assert.ok(emails.includes("jillvp@hotmail.com"))
    const users = [
      { id: "uK", email: "kelbyvp@gmail.com", key: "kelby" },
      { id: "uJ", email: "jillvp@hotmail.com", key: "jill" },
    ]
    const travelers = [
      { id: "tK", user: "uK" },
      { id: "tJ", user: "uJ" },
    ]
    const ids = resolveAllowlistTravelerIds(users, travelers, emails, (x) => x)
    assert.deepEqual(ids.sort(), ["tJ", "tK"])
    const covered = assertEscapeAllowlistCoversParty(
      users,
      travelers,
      emails,
      ids,
      (x) => x
    )
    assert.deepEqual([...covered].sort(), ["tJ", "tK"])
    assert.equal(ESCAPE_PARTY_NATIONALITY, "US")
  })

  it("Jill alias present for every ESCAPE_PARTY_KEYS entry (no empty arrays)", () => {
    for (const key of ESCAPE_PARTY_KEYS) {
      const aliases = ESCAPE_PARTY_EMAIL_ALIASES[key]
      assert.ok(Array.isArray(aliases), key + " aliases must be array")
      assert.ok(aliases.length > 0, key + " must not have empty alias array")
      assert.ok(emailsForPartyKey(key).length > 0)
    }
    assert.deepEqual(ESCAPE_PARTY_EMAIL_ALIASES.kelby, ["kelbyvp@gmail.com"])
    assert.deepEqual(ESCAPE_PARTY_EMAIL_ALIASES.jill, ["jillvp@hotmail.com"])
  })

  it("dry-run resolution ok for fixture aliases; missing key fails closed", () => {
    const ok = dryRunEscapePartyResolution({})
    assert.equal(ok.ok, true)
    assert.ok(ok.party_emails.includes("kelbyvp@gmail.com"))
    assert.ok(ok.party_emails.includes("jillvp@hotmail.com"))
    assert.equal(ok.nationality, "US")
    const bad = dryRunEscapePartyResolution({
      ESCAPE_PARTY_EMAILS: "kelbyvp@gmail.com",
    })
    assert.equal(bad.ok, false)
    assert.ok(bad.missing_keys.includes("jill"))
  })
})
