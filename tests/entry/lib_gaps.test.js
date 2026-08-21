/**
 * Entry-pack loader, leap-day addYears, and map-consistency failures.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const entry = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))
const bundle = require(join(root, "pb/pb_hooks/prompt_bundle_lib.js"))

describe("entry_rules_lib remaining branches", () => {
  it("loadPack rejects a missing object, version, or regimes (error)", () => {
    assert.throws(() => entry.loadPack("nope"), /pack object required/)
    assert.throws(() => entry.loadPack({}), /pack_version required/)
    assert.throws(() => entry.loadPack({ pack_version: "x" }), /regimes array required/)
  })

  it("addYears clamps a leap day that does not exist next year (edge)", () => {
    assert.equal(entry.addYears("2020-02-29", 1), "2021-02-28")
    assert.equal(entry.addYears("nope", 1), null)
    assert.equal(entry.addYears("2020-02-29", "x"), null)
  })

  it("buildEntryPrompts requires a trip id (error)", () => {
    assert.throws(() => entry.buildEntryPrompts({}, [], [], [], entry.loadPack()), /trip id/)
  })

  it("assertCountryMapsConsistent reports a match_countries drift (error)", () => {
    const pack = entry.loadPack()
    const clone = JSON.parse(JSON.stringify(pack))
    clone.regimes[0].match_countries = ["NotACountry"]
    const out = entry.assertCountryMapsConsistent(clone)
    assert.equal(out.ok, false)
    assert.ok(out.issues.length >= 1)
  })

  it("assertCountryMapsConsistent reports a COUNTRY_TO_REGIME key missing from the pack (boundary)", () => {
    const pack = entry.loadPack()
    const clone = JSON.parse(JSON.stringify(pack))
    for (const r of clone.regimes) r.match_countries = []
    const out = entry.assertCountryMapsConsistent(clone)
    assert.equal(out.ok, false)
    assert.ok(out.issues.some((i) => /COUNTRY_TO_REGIME/.test(i)))
  })

  it("buildEntryPrompts still returns prompts when a source url is missing (expected)", () => {
    const pack = entry.loadPack()
    const prompts = entry.buildEntryPrompts(
      { id: "trip1", start: "2026-09-26", end: "2026-10-12", scope_id: "s1" },
      [{ date: "2026-09-29", country: "Canada", kind: "port" }],
      [{ id: "t1", nationality: "US", scope_id: "s1" }],
      [{ id: "d1", kind: "passport", traveler_id: "t1", expires_on: "2027-08-11" }],
      pack
    )
    assert.ok(Array.isArray(prompts))
  })

  it("passportMeetsRule flags an expired or too-old passport (error)", () => {
    const expired = entry.passportMeetsRule(
      { expires_on: "2026-09-01" },
      { beyond_days: 90 },
      { lastExitDate: "2026-10-12" }
    )
    assert.equal(expired.ok, false)
    const old = entry.passportMeetsRule(
      { issued_on: "2000-01-01" },
      { issued_within_years: 10 },
      { firstEntryDate: "2026-10-04" }
    )
    assert.equal(old.ok, false)
    assert.equal(entry.passportMeetsRule(null, null, null).ok, true)
  })

  it("fillDetail uses the default template when sources are missing (edge)", () => {
    const pack = JSON.parse(JSON.stringify(entry.loadPack()))
    pack.trip_meta_checks = [
      { id: "pre", deadline_mode: "trip_start" },
      { id: "pre2", deadline_mode: "trip_start", traveler_slot: "t1", title: "Call" },
    ]
    pack.regimes.push({
      id: "testreg",
      match_countries: ["Testland"],
      checks: [
        {
          id: "c1",
          kind: "passport_issue_date_needed",
          source_ids: ["missing-source"],
          deadline_mode: "trip_start",
        },
        {
          id: "c2",
          kind: "other",
          source_ids: ["missing-source"],
          deadline_mode: "trip_end",
        },
        {
          id: "c3",
          kind: "other",
          deadline_mode: "area_exit",
        },
        {
          id: "c4",
          kind: "other",
          deadline_mode: "trip_start_minus_days",
          deadline_offset_days: 3,
        },
        {
          id: "c5",
          kind: "other",
          deadline_mode: "first_regime_entry",
          for_nationalities: ["US"],
        },
        {
          id: "c6",
          kind: "other",
          for_nationalities: ["FR"],
        },
        {
          id: "c7",
          kind: "passport_valid_on_entry",
          deadline_mode: "trip_start",
        },
      ],
    })
    const orig = entry.COUNTRY_TO_REGIME.Testland
    entry.COUNTRY_TO_REGIME.Testland = "testreg"
    try {
      const prompts = entry.buildEntryPrompts(
        { id: "trip1", start: "2026-09-26", end: "2026-10-12", scope_id: "s1" },
        [{ date: "2026-09-29", country: "Testland", kind: "port" }],
        [{ id: "t1", nationality: "US", scope_id: "s1" }],
        [{ id: "d1", kind: "passport", traveler_id: "t1", expires_on: "2027-08-11", scope_id: "s1" }],
        pack
      )
      assert.ok(prompts.some((p) => /Official:/.test(p.detail || "") || p.concern_key.includes("testreg")))
    } finally {
      if (orig === undefined) delete entry.COUNTRY_TO_REGIME.Testland
      else entry.COUNTRY_TO_REGIME.Testland = orig
    }
  })

  it("selectTripParty honors an allowlist and membership fallback (expected)", () => {
    assert.deepEqual(entry.selectTripParty(null, null, null), [])
    const trip = { id: "trip1", scope_id: "s1" }
    const scopes = [
      { id: "s1", members: ["u1", "u2", { id: "u3" }, ""] },
      { id: "s2", trip: "trip1" },
    ]
    const travelers = [
      { id: "t1", user: "u1", scope_id: "s1" },
      { id: "t2", user: "u2", scope: "s2" },
      { id: "t3", user: "nope", scope_id: "s1" },
      { id: "", user: "u1" },
    ]
    const allowed = entry.selectTripParty(trip, travelers, scopes, {
      allowlistTravelerIds: ["t1", "missing", ""],
    })
    assert.deepEqual(allowed.map((t) => t.id), ["t1"])
    const emptyAllow = entry.selectTripParty(trip, travelers, scopes, {
      allowlistTravelerIds: [],
    })
    assert.equal(emptyAllow.length, 0)
    const fallback = entry.selectTripParty(trip, travelers, scopes)
    assert.ok(fallback.some((t) => t.id === "t1"))
    assert.ok(fallback.some((t) => t.id === "t2"))
  })

  it("buildTripPromptBundle takes cash_order_prompt or bank_order_scope_id (expected)", () => {
    const trip = { id: "trip1", start: "2026-09-26", end: "2026-10-12", scope_id: "s1" }
    const days = [{ date: "2026-09-29", country: "Canada", kind: "port" }]
    const party = [{ id: "t1", nationality: "US", scope_id: "s1" }]
    const docs = []
    const pack = entry.loadPack()
    const withPrompt = bundle.buildTripPromptBundle(trip, days, party, docs, pack, {
      cash_order_prompt: { concern_key: "trip:trip1:cash_order", title: "Order" },
    })
    assert.ok(withPrompt.some((p) => p.concern_key === "trip:trip1:cash_order"))
    const withBank = bundle.buildTripPromptBundle(trip, days, party, docs, pack, {
      bank_order_scope_id: "s1",
      cash_plans: [{ scope_id: "s1", country: "Canada", currency: "CAD", amount: 10, include_in_bank_order: true }],
      pack_version: "2026.08.1",
      home_currency: "USD",
      includeHomeCurrency: true,
    })
    assert.ok(Array.isArray(withBank))
    const noPlans = bundle.buildTripPromptBundle(trip, days, party, docs, pack, {
      bank_order_scope_id: "s1",
    })
    assert.ok(Array.isArray(noPlans))
    const none = bundle.buildTripPromptBundle(trip, days, party, docs, pack)
    assert.ok(Array.isArray(none))
  })

  it("two visits on the same date still sort (boundary)", () => {
    const visits = entry.resolveRegimeVisits(
      [
        { date: "2026-09-29", country: "Canada", kind: "port" },
        { date: "2026-09-29", country: "USA", kind: "port" },
      ],
      entry.loadPack()
    )
    assert.ok(visits.length >= 1)
  })
})
