/**
 * Pure entry-rules tests - Brief 03 PR1.
 * Expected, edge, and error paths. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { spawnSync } from "node:child_process"
import fs from "node:fs"
import os from "node:os"
import { DAY_DEFS } from "../fixtures/reference-trip-data.js"
import {
  comparePacks,
  contentHash,
  loadJsonPack,
  defaultPaths,
} from "../../tools/sync-entry-pack.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const {
  loadPack,
  normalizeCountry,
  normalizeNationality,
  resolveRegimeVisits,
  selectTripParty,
  buildEntryPrompts,
  entryConcernKey,
  entryMetaConcernKey,
  passportMeetsRule,
  ACTIVE_PACK_VERSION,
  assertCountryMapsConsistent,
} = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))
const { buildTripPromptBundle } = require(
  join(root, "pb/pb_hooks/prompt_bundle_lib.js")
)

const pack = loadPack()

const trip = {
  id: "escape1",
  scope_id: "scopeTrip",
  start: "2026-09-26",
  end: "2026-10-12",
}

const scopes = [
  {
    id: "scopeTrip",
    members: ["userKelby", "userJill", "userClint"],
    trip: "escape1",
  },
  { id: "scopeKelby", members: ["userKelby"], trip: "escape1" },
  { id: "scopeJill", members: ["userJill"], trip: "escape1" },
  { id: "scopeClint", members: ["userClint"], trip: "escape1" },
  { id: "scopeOut", members: ["userOut"], trip: null },
]

const travelersUS = [
  {
    id: "travKelby",
    user: "userKelby",
    scope_id: "scopeKelby",
    nationality: "US",
  },
  {
    id: "travJill",
    user: "userJill",
    scope_id: "scopeJill",
    nationality: "US",
  },
]

const outsider = {
  id: "travOut",
  user: "userOut",
  scope_id: "scopeOut",
  nationality: "US",
}

const docsUS = [
  {
    id: "passKelby",
    kind: "passport",
    traveler_id: "travKelby",
    scope_id: "scopeKelby",
    expires_on: "2030-01-01",
    issued_on: "2020-01-01",
  },
  {
    id: "passJill",
    kind: "passport",
    traveler_id: "travJill",
    scope_id: "scopeJill",
    expires_on: "2030-01-01",
    issued_on: "2020-01-01",
  },
]

function keysFor(prompts, travelerId) {
  return prompts
    .filter((p) => p.traveler_id === travelerId || String(p.concern_key).includes(travelerId))
    .map((p) => p.concern_key)
}

describe("entry rules pack + library", () => {
  it("ACTIVE_PACK_VERSION matches pack", () => {
    assert.equal(ACTIVE_PACK_VERSION, "2026.08.1")
    assert.equal(pack.pack_version, ACTIVE_PACK_VERSION)
    assert.equal(pack.observed_on, "2026-08-11")
    assert.match(pack.disclaimer, /not legal advice/i)
  })

  it("DAY_DEFS resolves canada / schengen / gibraltar visits", () => {
    const visits = resolveRegimeVisits(DAY_DEFS, pack)
    const by = Object.fromEntries(visits.map((v) => [v.regimeId, v]))
    assert.equal(by.canada.firstEntryDate, "2026-09-28")
    assert.equal(by.canada.lastExitDate, "2026-09-29")
    assert.equal(by.schengen.firstEntryDate, "2026-10-04")
    assert.equal(by.schengen.lastExitDate, "2026-10-12")
    assert.equal(by.gibraltar.firstEntryDate, "2026-10-07")
    assert.equal(by.gibraltar.lastExitDate, "2026-10-07")
  })

  it("DAY_DEFS country coverage maps or intentional no-regime", () => {
    const intentional = new Set(["", "USA"])
    for (const day of DAY_DEFS) {
      const c = (day.country || "").trim()
      if (intentional.has(c)) {
        assert.equal(normalizeCountry(c), "")
        continue
      }
      const regime = normalizeCountry(c)
      assert.ok(
        regime,
        "expected regime for country " + JSON.stringify(c) + " on " + day.date
      )
    }
    assert.equal(normalizeCountry("UK territory"), "gibraltar")
    assert.equal(normalizeCountry("Gibraltar"), "gibraltar")
    assert.equal(normalizeCountry("Portugal"), "schengen")
    assert.equal(normalizeCountry("Spain"), "schengen")
    assert.equal(normalizeCountry("Canada"), "canada")
    assert.equal(normalizeCountry("canada"), "canada")
    assert.equal(normalizeCountry("CANADA"), "canada")
    assert.equal(normalizeCountry("uk territory"), "gibraltar")
  })

  it("resolveRegimeVisits matches wrong case / alias countries for Escape DAY_DEFS", () => {
    const weirdDays = DAY_DEFS.map((d) => {
      const c = (d.country || "").trim()
      if (c === "Canada") return { ...d, country: "canada" }
      if (c === "Portugal") return { ...d, country: "PORTUGAL" }
      if (c === "Spain") return { ...d, country: "spain" }
      if (c === "UK territory") return { ...d, country: "gibraltar" }
      return { ...d }
    })
    const visits = resolveRegimeVisits(weirdDays, pack)
    const by = Object.fromEntries(visits.map((v) => [v.regimeId, v]))
    assert.ok(by.canada, "canada regime from lowercase")
    assert.ok(by.schengen, "schengen from PORTUGAL/spain")
    assert.ok(by.gibraltar, "gibraltar alias from normalizeCountry map")
    assert.equal(by.canada.firstEntryDate, "2026-09-28")
    assert.equal(by.schengen.firstEntryDate, "2026-10-04")
    assert.equal(by.gibraltar.firstEntryDate, "2026-10-07")
  })

  it("US cruise has canada entry_docs + passport_valid and no eTA-required claim", () => {
    const party = selectTripParty(trip, travelersUS, scopes, {})
    const prompts = buildEntryPrompts(trip, DAY_DEFS, party, docsUS, pack)
    const kelby = keysFor(prompts, "travKelby")
    assert.ok(kelby.some((k) => k.includes(":canada:entry_docs:")))
    assert.ok(kelby.some((k) => k.includes(":canada:passport_valid:")))
    for (const p of prompts) {
      const blob = (p.title || "") + " " + (p.detail || "") + " " + p.concern_key
      // Allow "do not need eTA" / "eTA-exempt"; forbid affirmative required claims.
      const positive =
        /\b(?:needs|required to obtain|must obtain|requires)\b[^\n.]{0,40}\beTA\b/i.test(
          blob
        ) || /\beTA\b[^\n.]{0,40}\b(?:is required|are required|required)\b/i.test(blob)
      assert.ok(!positive, "must not claim eTA required: " + blob.slice(0, 160))
      assert.ok(!p.concern_key.includes(":CA_eTA:"))
      assert.ok(!p.concern_key.toLowerCase().includes("eta_required"))
    }
    const entryDocs = prompts.find((p) =>
      p.concern_key.includes(":canada:entry_docs:travKelby")
    )
    assert.match(entryDocs.detail, /eTA-exempt|do not need eTA/i)
  })

  it("US traveler gets EES, ETIAS, Gibraltar", () => {
    const party = selectTripParty(trip, travelersUS, scopes, {})
    const prompts = buildEntryPrompts(trip, DAY_DEFS, party, docsUS, pack)
    const kelby = keysFor(prompts, "travKelby")
    assert.ok(kelby.some((k) => k.includes(":schengen:ees:")))
    assert.ok(kelby.some((k) => k.includes(":schengen:etias:")))
    assert.ok(kelby.some((k) => k.includes(":gibraltar:entry_rules:")))
    const etias = prompts.find((p) =>
      p.concern_key.includes(":schengen:etias:travKelby")
    )
    assert.equal(etias.authority, "unknown")
  })

  it("missing nationality emits meta nationality_needed", () => {
    const noNat = [
      {
        id: "travClint",
        user: "userClint",
        scope_id: "scopeClint",
      },
    ]
    const party = selectTripParty(trip, noNat, scopes, {})
    assert.equal(party.length, 1)
    const prompts = buildEntryPrompts(trip, DAY_DEFS, party, [], pack)
    assert.ok(
      prompts.some(
        (p) =>
          p.concern_key ===
          entryMetaConcernKey("escape1", "nationality_needed", "travClint")
      )
    )
    // Fail-closed: no regime traveler checks until nationality is set.
    // Trip-meta (pre_departure_verify) may still emit.
    const travEntry = prompts.filter(
      (p) =>
        p.traveler_id === "travClint" &&
        String(p.concern_key).startsWith("entry:") &&
        !String(p.concern_key).includes(":meta:nationality_needed:")
    )
    assert.equal(travEntry.length, 0)
    assert.ok(
      !prompts.some(
        (p) =>
          p.traveler_id === "travClint" &&
          /:(canada|schengen|gibraltar):/.test(p.concern_key)
      )
    )
  })

  it("normalizeNationality maps USA to US so for_nationalities match", () => {
    assert.equal(normalizeNationality("USA"), "US")
    assert.equal(normalizeNationality("us"), "US")
    assert.equal(normalizeNationality(""), "")
    assert.equal(normalizeNationality(null), "")
    const usaTrav = [
      {
        id: "travKelby",
        user: "userKelby",
        scope_id: "scopeKelby",
        nationality: "USA",
      },
    ]
    const prompts = buildEntryPrompts(trip, DAY_DEFS, usaTrav, docsUS, pack)
    assert.ok(
      prompts.some((p) => p.concern_key.includes(":canada:entry_docs:travKelby")),
      "USA must normalize to US for canada entry_docs"
    )
    assert.ok(
      prompts.some((p) => p.concern_key.includes(":schengen:etias:travKelby"))
    )
    assert.ok(
      !prompts.some((p) =>
        p.concern_key.includes(":meta:nationality_needed:travKelby")
      )
    )
  })

  it("outsider not in party yields zero entry keys", () => {
    const party = selectTripParty(
      trip,
      [...travelersUS, outsider],
      scopes,
      {}
    )
    assert.ok(!party.some((t) => t.id === "travOut"))
    const prompts = buildEntryPrompts(
      trip,
      DAY_DEFS,
      party,
      docsUS,
      pack
    )
    assert.ok(!prompts.some((p) => String(p.concern_key).includes("travOut")))
    const empty = buildEntryPrompts(trip, DAY_DEFS, [], docsUS, pack)
    assert.equal(empty.length, 0)
  })

  it("passportMeetsRule: before exit fails, on exit ok", () => {
    const visit = {
      firstEntryDate: "2026-10-04",
      lastExitDate: "2026-10-12",
    }
    const params = { beyond_days: 0, issued_within_years: 10 }
    assert.equal(
      passportMeetsRule(
        { expires_on: "2026-10-11", issued_on: "2020-01-01" },
        params,
        visit
      ).ok,
      false
    )
    assert.equal(
      passportMeetsRule(
        { expires_on: "2026-10-12", issued_on: "2020-01-01" },
        params,
        visit
      ).ok,
      true
    )
    assert.equal(
      passportMeetsRule({ expires_on: "2026-10-12" }, params, visit).ok,
      true,
      "missing issued_on does not fail fitness"
    )
  })

  it("always-emit ignores failed fitness; neutral Schengen title", () => {
    const badDoc = [
      {
        id: "passKelby",
        kind: "passport",
        traveler_id: "travKelby",
        scope_id: "scopeKelby",
        expires_on: "2026-10-01",
        issued_on: "2010-01-01",
      },
    ]
    const party = [travelersUS[0]]
    const fitness = passportMeetsRule(
      badDoc[0],
      {
        beyond_days: 0,
        issued_within_years: 10,
      },
      { firstEntryDate: "2026-10-04", lastExitDate: "2026-10-12" }
    )
    assert.equal(fitness.ok, false)
    const prompts = buildEntryPrompts(trip, DAY_DEFS, party, badDoc, pack)
    const confirm = prompts.find((p) =>
      p.concern_key.includes(":schengen:passport_beyond_exit:travKelby")
    )
    assert.ok(confirm, "must still emit passport_beyond_exit")
    assert.equal(
      confirm.title,
      "Confirm Schengen passport rules for this sailing"
    )
    assert.ok(!/fails/i.test(confirm.title))
  })

  it("emits passport_issue_date_needed when issued_on missing", () => {
    const docs = [
      {
        id: "passKelby",
        kind: "passport",
        traveler_id: "travKelby",
        scope_id: "scopeKelby",
        expires_on: "2030-01-01",
      },
    ]
    const prompts = buildEntryPrompts(
      trip,
      DAY_DEFS,
      [travelersUS[0]],
      docs,
      pack
    )
    assert.ok(
      prompts.some((p) =>
        p.concern_key.includes(
          ":schengen:passport_issue_date_needed:travKelby"
        )
      )
    )
  })

  it("for_nationalities excludes other nationalities", () => {
    const gb = [
      {
        id: "travKelby",
        user: "userKelby",
        scope_id: "scopeKelby",
        nationality: "GB",
      },
    ]
    const prompts = buildEntryPrompts(trip, DAY_DEFS, gb, docsUS, pack)
    assert.ok(
      !prompts.some((p) => p.concern_key.includes(":canada:entry_docs:"))
    )
    assert.ok(!prompts.some((p) => p.concern_key.includes(":schengen:etias:")))
    assert.ok(
      prompts.some((p) => p.concern_key.includes(":canada:passport_valid:"))
    )
  })

  it("empty Gibraltar URL does not throw and detail is set", () => {
    const prompts = buildEntryPrompts(
      trip,
      DAY_DEFS,
      [travelersUS[0]],
      docsUS,
      pack
    )
    const gib = prompts.find((p) =>
      p.concern_key.includes(":gibraltar:entry_rules:travKelby")
    )
    assert.ok(gib)
    assert.ok(gib.detail && gib.detail.length > 0)
    const src = pack.sources.find((s) => s.id === "gibraltar_border")
    assert.equal(src.url, "")
  })

  it("loadPack throws when pack_version or regimes missing", () => {
    assert.throws(() => loadPack({ regimes: [] }), /pack_version/)
    assert.throws(
      () => loadPack({ pack_version: "x" }),
      /regimes/
    )
  })

  it("every entry prompt has source entry, metadata, short keys, bounded detail", () => {
    const party = selectTripParty(trip, travelersUS, scopes, {
      allowlistTravelerIds: ["travKelby", "travJill"],
    })
    const prompts = buildEntryPrompts(trip, DAY_DEFS, party, docsUS, pack)
    assert.ok(prompts.length > 0)
    for (const p of prompts) {
      assert.equal(p.source, "entry")
      assert.equal(p.module, "entry")
      assert.ok(p.authority)
      assert.equal(p.pack_version, pack.pack_version)
      assert.ok(typeof p.detail === "string")
      assert.ok(p.detail.length <= 1000)
      assert.ok(p.concern_key.length < 200)
      assert.ok(p.scope_id)
    }
    const meta = prompts.find((p) =>
      p.concern_key.includes(":meta:pre_departure_verify:system")
    )
    assert.ok(meta)
    assert.equal(meta.traveler_id, null)
    assert.equal(meta.scope_id, "scopeTrip")
    assert.equal(meta.deadline, "2026-09-12")
  })

  it("buildTripPromptBundle order is relative then passport then entry", () => {
    const bundle = buildTripPromptBundle(
      trip,
      DAY_DEFS,
      [travelersUS[0]],
      docsUS,
      pack
    )
    const firstEntry = bundle.findIndex((p) => p.source === "entry")
    const firstRelative = bundle.findIndex((p) =>
      String(p.concern_key).startsWith("trip:")
    )
    const firstWatch = bundle.findIndex((p) =>
      String(p.concern_key).startsWith("watch:")
    )
    assert.ok(firstRelative >= 0)
    assert.ok(firstWatch > firstRelative)
    assert.ok(firstEntry > firstWatch)
  })

  it("concern key helpers match BNF", () => {
    assert.equal(
      entryConcernKey("escape1", "canada", "entry_docs", "travKelby"),
      "entry:escape1:canada:entry_docs:travKelby"
    )
    assert.equal(
      entryMetaConcernKey("escape1", "pre_departure_verify", "system"),
      "entry:escape1:meta:pre_departure_verify:system"
    )
  })

  it("pack twin sync fails on drift and passes on repo twins", () => {
    const { jsonPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    const jsPack = require(join(root, "pb/pb_hooks/entry_rules_pack.js"))
    const ok = comparePacks(jsonPack, jsPack)
    assert.equal(ok.ok, true, ok.issues.join("; "))

    const drifted = structuredClone(jsonPack)
    drifted.regimes[0].label = "DRIFTED"
    const bad = comparePacks(jsonPack, drifted)
    assert.equal(bad.ok, false)
    assert.ok(bad.issues.some((i) => /content hash/.test(i)))

    const verDrift = structuredClone(jsonPack)
    verDrift.pack_version = "2099.01.1"
    const badVer = comparePacks(jsonPack, verDrift)
    assert.equal(badVer.ok, false)

    const tmpDir = fs.mkdtempSync(join(os.tmpdir(), "entry-pack-"))
    const badJs = join(tmpDir, "entry_rules_pack.js")
    fs.writeFileSync(
      badJs,
      "module.exports = " + JSON.stringify(drifted) + "\n",
      "utf8"
    )
    const res = spawnSync(
      process.execPath,
      [join(root, "tools/sync-entry-pack.mjs")],
      {
        env: {
          ...process.env,
          ENTRY_PACK_JSON: jsonPath,
          ENTRY_PACK_JS: badJs,
        },
        encoding: "utf8",
      }
    )
    assert.notEqual(res.status, 0)
    assert.match(res.stderr || "", /diverge/)
  })

  it("sync-entry-pack.mjs exits 0 on current twins", () => {
    const res = spawnSync(
      process.execPath,
      [join(root, "tools/sync-entry-pack.mjs")],
      { cwd: root, encoding: "utf8" }
    )
    assert.equal(res.status, 0, res.stderr || res.stdout)
    assert.match(res.stdout || "", /OK sync-entry-pack/)
    assert.ok(contentHash(pack).length === 64)
  })
})


describe("brief03 QA pass extras", () => {
  it("empty allowlist array is fail-closed (no membership fallback)", () => {
    const party = selectTripParty(trip, travelersUS, scopes, {
      allowlistTravelerIds: [],
    })
    assert.equal(party.length, 0)
    const prompts = buildEntryPrompts(trip, DAY_DEFS, party, docsUS, pack)
    assert.equal(prompts.length, 0)
  })

  it("country match is case/alias insensitive via normalizeCountry", () => {
    assert.equal(normalizeCountry("canada"), "canada")
    assert.equal(normalizeCountry("CANADA"), "canada")
    assert.equal(normalizeCountry("Canada"), "canada")
    assert.equal(normalizeCountry("portugal"), "schengen")
    assert.equal(normalizeCountry("SPAIN"), "schengen")
    assert.equal(normalizeCountry("gibraltar"), "gibraltar")
    assert.equal(normalizeCountry("uk territory"), "gibraltar")
    const visits = resolveRegimeVisits(
      [
        { date: "2026-09-28", country: "canada" },
        { date: "2026-10-04", country: "PORTUGAL" },
        { date: "2026-10-07", country: "gibraltar" },
      ],
      pack
    )
    const by = Object.fromEntries(visits.map((v) => [v.regimeId, v]))
    assert.ok(by.canada)
    assert.ok(by.schengen)
    assert.ok(by.gibraltar)
  })

  it("COUNTRY_TO_REGIME and pack.match_countries stay consistent", () => {
    const res = assertCountryMapsConsistent(pack)
    assert.equal(res.ok, true, (res.issues || []).join("; "))
  })

  it("normalizeNationality maps USA->US; fail-closed skips regimes", () => {
    assert.equal(normalizeNationality("USA"), "US")
    assert.equal(normalizeNationality("us"), "US")
    assert.equal(normalizeNationality(""), "")
    const noNat = [
      { id: "travKelby", user: "userKelby", scope_id: "scopeKelby" },
    ]
    const prompts = buildEntryPrompts(trip, DAY_DEFS, noNat, docsUS, pack)
    assert.ok(
      prompts.some((p) =>
        p.concern_key.includes(":meta:nationality_needed:travKelby")
      )
    )
    assert.ok(
      !prompts.some((p) => p.concern_key.includes(":canada:")),
      "must skip regime checks without nationality"
    )
    assert.ok(!prompts.some((p) => p.concern_key.includes(":schengen:")))
  })

  it("USA nationality unlocks US-gated canada entry_docs", () => {
    const party = [
      {
        id: "travKelby",
        user: "userKelby",
        scope_id: "scopeKelby",
        nationality: "USA",
      },
    ]
    const prompts = buildEntryPrompts(trip, DAY_DEFS, party, docsUS, pack)
    assert.ok(
      prompts.some((p) => p.concern_key.includes(":canada:entry_docs:travKelby"))
    )
    assert.ok(
      prompts.some((p) => p.concern_key.includes(":schengen:etias:travKelby"))
    )
  })

  it("first_entry_only false splits non-contiguous Canada visits", () => {
    const days = [
      { date: "2026-09-28", country: "Canada" },
      { date: "2026-09-29", country: "Canada" },
      // gap
      { date: "2026-10-05", country: "Canada" },
    ]
    const visits = resolveRegimeVisits(days, pack)
    const canada = visits.filter((v) => v.regimeId === "canada")
    assert.equal(canada.length, 2, "canada first_entry_only=false => contiguous runs")
    assert.equal(canada[0].firstEntryDate, "2026-09-28")
    assert.equal(canada[0].lastExitDate, "2026-09-29")
    assert.equal(canada[1].firstEntryDate, "2026-10-05")
    assert.equal(canada[1].lastExitDate, "2026-10-05")

    // Schengen first_entry_only=true collapses across gap
    const schDays = [
      { date: "2026-10-04", country: "Portugal" },
      { date: "2026-10-08", country: "Spain" },
    ]
    const sch = resolveRegimeVisits(schDays, pack).filter(
      (v) => v.regimeId === "schengen"
    )
    assert.equal(sch.length, 1)
    assert.equal(sch[0].firstEntryDate, "2026-10-04")
    assert.equal(sch[0].lastExitDate, "2026-10-08")
  })

  it("pre_departure_verify detail goes through fillDetail/{source_url}", () => {
    const prompts = buildEntryPrompts(trip, DAY_DEFS, [travelersUS[0]], docsUS, pack)
    const meta = prompts.find((p) =>
      p.concern_key.includes(":meta:pre_departure_verify:system")
    )
    assert.ok(meta)
    assert.ok(typeof meta.detail === "string" && meta.detail.length > 0)
    // Default template includes Official: {source_url}; with empty source_ids URL may be blank
    assert.match(meta.detail, /Checklist only|not legal advice|Official:/i)
  })

  it("defaultPaths derives JSON name from ACTIVE_PACK_VERSION", () => {
    const paths = defaultPaths()
    assert.ok(paths.jsonPath.endsWith(ACTIVE_PACK_VERSION + ".json"))
    assert.equal(paths.packVersion, ACTIVE_PACK_VERSION)
  })
})

describe("C23 fail-closed deadline, country, and mode", () => {
  const partyOne = [travelersUS[0]]

  it("throws on an unmapped country (error)", () => {
    assert.throws(
      () =>
        resolveRegimeVisits(
          [{ date: "2026-10-04", country: "Atlantis" }],
          pack
        ),
      /unmapped country|matches no regime/i
    )
  })

  it("throws when a country maps to a regime missing from the pack (error)", () => {
    const slim = {
      pack_version: "test.0",
      regimes: [],
    }
    assert.throws(
      () =>
        resolveRegimeVisits(
          [{ date: "2026-09-28", country: "Canada" }],
          slim
        ),
      /unknown regime|matches no regime|unmapped/i
    )
  })

  it("skips USA embark and empty sea-day country (edge)", () => {
    const visits = resolveRegimeVisits(
      [
        { date: "2026-09-26", country: "USA" },
        { date: "2026-09-27", country: "" },
        { date: "2026-09-28", country: "Canada" },
      ],
      pack
    )
    assert.equal(visits.length, 1)
    assert.equal(visits[0].regimeId, "canada")
    assert.equal(normalizeCountry("USA"), "")
  })

  it("throws on an unknown deadline_mode (error)", () => {
    const modePack = {
      pack_version: "test.0",
      regimes: [
        {
          id: "canada",
          match_countries: ["Canada"],
          first_entry_only: true,
          checks: [
            {
              id: "docs",
              kind: "regime_checklist",
              deadline_mode: "not_a_mode",
              title: "Verify docs",
            },
          ],
        },
      ],
      trip_meta_checks: [],
    }
    assert.throws(
      () =>
        buildEntryPrompts(
          trip,
          [{ date: "2026-09-28", country: "Canada" }],
          partyOne,
          docsUS,
          modePack
        ),
      /unknown deadline_mode|unknown mode/i
    )
  })

  it("throws on an unknown meta deadline_mode (error)", () => {
    const metaPack = {
      pack_version: "test.0",
      regimes: [],
      trip_meta_checks: [
        {
          id: "pre_departure_verify",
          deadline_mode: "not_a_mode",
          title: "Re-check",
          traveler_slot: "system",
        },
      ],
    }
    assert.throws(
      () => buildEntryPrompts(trip, [], partyOne, docsUS, metaPack),
      /unknown deadline_mode|unknown mode/i
    )
  })

  it("throws on an unparsable regime-check deadline (error)", () => {
    const startPack = {
      pack_version: "test.0",
      regimes: [
        {
          id: "canada",
          match_countries: ["Canada"],
          first_entry_only: true,
          checks: [
            {
              id: "docs",
              kind: "regime_checklist",
              deadline_mode: "trip_start",
              title: "Verify docs",
            },
          ],
        },
      ],
      trip_meta_checks: [],
    }
    assert.throws(
      () =>
        buildEntryPrompts(
          { id: "escape1", start: "not-a-date", end: "2026-10-12" },
          [{ date: "2026-09-28", country: "Canada" }],
          partyOne,
          docsUS,
          startPack
        ),
      /unparsable deadline/i
    )
  })

  it("throws on an unparsable meta deadline (error)", () => {
    assert.throws(
      () =>
        buildEntryPrompts(
          { id: "escape1", start: "not-a-date" },
          [{ date: "2026-09-28", country: "Canada" }],
          partyOne,
          docsUS,
          pack
        ),
      /unparsable deadline/i
    )
  })

  it("known deadline modes still emit (expected)", () => {
    const prompts = buildEntryPrompts(trip, DAY_DEFS, partyOne, docsUS, pack)
    assert.ok(prompts.some((p) => p.concern_key.includes(":canada:entry_docs:")))
    const meta = prompts.find((p) =>
      p.concern_key.includes(":meta:pre_departure_verify:system")
    )
    assert.ok(meta)
    assert.equal(meta.deadline, "2026-09-12")
  })
})
