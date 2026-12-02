/**
 * Seam 3a — fact phrases, subject key, derivePrompt (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { repoRoot } from "../support/repo-root.js"
import {
  DAYS_SPEC,
  HALIFAX_ROW,
  HALIFAX_CONTEXT,
  HALIFAX_PROMPT,
} from "./halifax_fixture.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const catalog = require(join(root, "host/pb_hooks/catalog.js"))
const lib = require(join(root, "host/pb_hooks/assets/artwork_prompt_lib.js"))
const pack = require(join(root, "host/pb_hooks/artwork_style_pack.js"))
const load = require(join(root, "host/pb_hooks/pipeline/load.js"))

function styleOf(name) {
  return pack.styles[name]
}

/**
 * There is one context function now, for every subject (invariant I3).
 * contextFromOccasion was the same body plus three pieces of per-subject
 * knowledge; those three are ARTWORK_OF.occasions slots, so the occasion
 * context is this call with that catalog row. The assertions are unchanged.
 */
function occasionContext(row) {
  return lib.contextFromSubject(row, catalog.ARTWORK_OF.occasions)
}

describe("ACTIVE_ARTWORK_PACK_VERSION", () => {
  it("names the curated pack", () => {
    assert.equal(lib.ACTIVE_ARTWORK_PACK_VERSION, "2026.08.1")
    assert.equal(pack.pack_version, "2026.08.1")
  })
})

describe("subjectFacts", () => {
  it("reads only spec.facts in spec order (expected)", () => {
    const facts = lib.subjectFacts("days", HALIFAX_ROW, DAYS_SPEC)
    assert.deepEqual(
      facts.map((f) => f.name),
      ["place_name", "country", "kind", "date"]
    )
    assert.equal(facts[0].value, "Halifax")
  })

  it("skips empty null and undefined values (edge)", () => {
    const facts = lib.subjectFacts(
      "days",
      { place_name: "Halifax", country: "", kind: null, date: undefined },
      DAYS_SPEC
    )
    assert.deepEqual(facts, [{ name: "place_name", value: "Halifax" }])
  })

  it("a field outside facts is absent (edge)", () => {
    const facts = lib.subjectFacts(
      "days",
      { ...HALIFAX_ROW, reservation: "65851725", traveler: "Kelby" },
      DAYS_SPEC
    )
    assert.equal(
      facts.some((f) => f.name === "reservation" || f.value === "Kelby"),
      false
    )
  })

  it("returns [] for a null row and never throws (boundary)", () => {
    assert.deepEqual(lib.subjectFacts("days", null, DAYS_SPEC), [])
    assert.deepEqual(lib.subjectFacts("days", undefined, DAYS_SPEC), [])
  })
})

describe("subjectKey", () => {
  it("builds days:canada/halifax (expected)", () => {
    assert.equal(
      lib.subjectKey("days", HALIFAX_ROW, DAYS_SPEC),
      "days:canada/halifax"
    )
  })

  it("empty country sea day is days:/port slug (expected)", () => {
    assert.equal(
      lib.subjectKey(
        "days",
        { country: "", place_name: "Atlantic crossing", kind: "sea" },
        DAYS_SPEC
      ),
      "days:/atlantic-crossing"
    )
    assert.equal(
      lib.subjectKey(
        "days",
        { country: "", place_name: "Atlantic", kind: "sea" },
        DAYS_SPEC
      ),
      "days:/atlantic"
    )
  })

  it("accents and spaces become an ASCII slug, stable (edge)", () => {
    const row = { country: "Portugal", place_name: "Ponta Delgada" }
    assert.equal(
      lib.subjectKey("days", row, DAYS_SPEC),
      "days:portugal/ponta-delgada"
    )
    const accented = { country: "Portugal", place_name: "São Miguel" }
    const a = lib.subjectKey("days", accented, DAYS_SPEC)
    const b = lib.subjectKey("days", accented, DAYS_SPEC)
    assert.equal(a, "days:portugal/sao-miguel")
    assert.equal(a, b)
  })

  it("null spec, null row, and null collection (boundary)", () => {
    assert.equal(lib.subjectKey("days", HALIFAX_ROW, null), "days:")
    assert.equal(lib.subjectKey("days", null, DAYS_SPEC), "days:/")
    assert.equal(lib.subjectKey(null, HALIFAX_ROW, DAYS_SPEC).startsWith(":"), true)
  })
})

describe("derivePrompt", () => {
  it("Halifax port day, frozen context, exact string (expected)", () => {
    const facts = lib.subjectFacts("days", HALIFAX_ROW, DAYS_SPEC)
    const out = lib.derivePrompt(
      facts,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(out.prompt, HALIFAX_PROMPT)
    assert.equal(out.negative, pack.negative)
  })

  it("getUniqueID is the occasion id assigned at add (expected)", () => {
    assert.equal(lib.getUniqueID({ id: "occ-pool-1" }), "occ-pool-1")
    assert.equal(lib.getUniqueID({ id: { id: "nested-id" } }), "nested-id")
    assert.equal(lib.getUniqueID(null), "")
    assert.equal(lib.getUniqueID({}), "")
    assert.notEqual(lib.getUniqueID({ id: "occ1" }), lib.getUniqueID({ id: "occ2" }))
  })

  it("two occasions of one kind keep distinct keys (expected)", () => {
    const spec = catalog.ARTWORK_OF.occasions
    const a = {
      id: "occ1",
      day: "day4",
      date: "2026-09-28",
      start: "08:00",
      label: "Breakfast",
      kind: "other",
    }
    const b = {
      id: "occ2",
      day: "day5",
      date: "2026-09-29",
      start: "08:00",
      label: "Breakfast",
      kind: "other",
    }
    // Step 2.7: the DATE separates two breakfasts, not the record id.
    assert.equal(
      lib.subjectKey("occasions", a, spec),
      "occasions:2026-09-28/08-00/breakfast"
    )
    assert.equal(
      lib.subjectKey("occasions", b, spec),
      "occasions:2026-09-29/08-00/breakfast"
    )
    assert.notEqual(
      lib.subjectKey("occasions", a, spec),
      lib.subjectKey("occasions", b, spec)
    )
    // Two events on ONE day are separated by the clock, or by the label.
    const later = { ...a, id: "occ-late", start: "09:15" }
    const other = { ...a, id: "occ-other", label: "Ashore" }
    assert.notEqual(
      lib.subjectKey("occasions", a, spec),
      lib.subjectKey("occasions", later, spec)
    )
    assert.notEqual(
      lib.subjectKey("occasions", a, spec),
      lib.subjectKey("occasions", other, spec)
    )
  })

  it("occasion prompt conveys itinerary fields and never a kind scene (expected)", () => {
    const spec = catalog.ARTWORK_OF.occasions
    const facts = lib.subjectFacts(
      "occasions",
      {
        label: "Captain's dinner",
        kind: "dinner",
        exposure: "indoor",
        dress_code: "smart",
      },
      spec
    )
    const out = lib.derivePrompt(facts, styleOf("journal-watercolour"), {
      timeOfDay: "evening",
    })
    assert.match(out.prompt, /Captain's dinner/)
    assert.match(out.prompt, /interior light/)
    assert.match(out.prompt, /smart/)
    assert.doesNotMatch(out.prompt, /a ship dining room/)
    assert.doesNotMatch(out.prompt, /cruise/)
    assert.equal(
      facts.some((f) => f.name === "kind"),
      false
    )
    const outdoor = lib.subjectFacts(
      "occasions",
      { label: "Pool / open deck", kind: "pool", exposure: "outdoor" },
      spec
    )
    const pool = lib.derivePrompt(
      outdoor,
      styleOf("journal-watercolour"),
      {}
    )
    assert.match(pool.prompt, /Pool and open deck/)
    assert.match(pool.prompt, /open air/)
    assert.doesNotMatch(pool.prompt, /sun deck/)
    assert.doesNotMatch(pool.prompt, /cruise/)
    assert.doesNotMatch(pool.prompt, /ship's swimming pool/)
    assert.doesNotMatch(pool.prompt, /a ship dining room/)
  })

  it("sea day with no place_name has no empty fragment and no double comma (edge)", () => {
    const facts = lib.subjectFacts(
      "days",
      { country: "Atlantic", kind: "sea", date: "2026-10-01" },
      DAYS_SPEC
    )
    const out = lib.derivePrompt(
      facts,
      styleOf("journal-watercolour"),
      { season: "early autumn light", timeOfDay: "morning" }
    )
    assert.equal(out.prompt.includes(",,"), false)
    assert.equal(/,\s*,/.test(out.prompt), false)
    assert.match(out.prompt, /open ocean from a ship's rail/)
    assert.doesNotMatch(out.prompt, /undefined/)
    assert.ok(out.prompt.length > 20)
  })

  it("renderFact returns empty for an unknown phrase mode (boundary)", () => {
    assert.equal(lib.renderFact("kind", "port"), "a harbour town")
    assert.equal(lib.renderFact("missing_fact", "x"), "")
    assert.equal(lib.renderFact("date", "2026-09-29"), "")
    assert.equal(lib.renderFact("place_name", null), "")
    pack.fact_phrases.bogus_mode = { mode: "other" }
    try {
      assert.equal(lib.renderFact("bogus_mode", "x"), "")
    } finally {
      delete pack.fact_phrases.bogus_mode
    }
  })

  it("contextFromSubject maps winter and an invalid date (edge)", () => {
    assert.equal(
      lib.contextFromSubject({ date: "2026-01-15", kind: "port" }).season,
      "winter light"
    )
    assert.equal(
      lib.contextFromSubject({ date: "2026-02-01", kind: "port" }).season,
      "winter light"
    )
    assert.equal(
      lib.contextFromSubject({ date: "2026-12-01", kind: "port" }).season,
      "winter light"
    )
    assert.equal(
      lib.contextFromSubject({ date: "2026-11-01", kind: "port" }).season,
      "late autumn light"
    )
    assert.equal(
      lib.contextFromSubject({ date: "2026-04-01", kind: "port" }).season,
      "spring light"
    )
    assert.equal(
      lib.contextFromSubject({ date: "2026-07-01", kind: "port" }).season,
      "summer light"
    )
    assert.equal(lib.contextFromSubject({ date: "bad", kind: "port" }).season, undefined)
    assert.equal(
      lib.contextFromSubject({ date: "2026-13-01", kind: "port" }).season,
      undefined
    )
    assert.equal(lib.contextFromSubject({ date: "2026-00-01", kind: "port" }).season, undefined)
  })

  it("start hour fills timeOfDay when kind has none (edge)", () => {
    assert.equal(lib.contextFromSubject({ start: "08:00", kind: "other" }).timeOfDay, "morning")
    assert.equal(lib.contextFromSubject({ start: "13:00" }).timeOfDay, "midday")
    assert.equal(lib.contextFromSubject({ start: "15:30" }).timeOfDay, "late afternoon")
    assert.equal(lib.contextFromSubject({ start: "18:30" }).timeOfDay, "evening")
    assert.equal(lib.contextFromSubject({ start: "24:00" }).timeOfDay, undefined)
    assert.equal(lib.contextFromSubject({ start: "00:15" }).timeOfDay, "morning")
    assert.equal(lib.contextFromSubject({ start: "" }).timeOfDay, undefined)
    assert.equal(
      lib.contextFromSubject({ start: "08:00", kind: "dinner" }).timeOfDay,
      "evening"
    )
  })

  it("occasion context carries the parent port as place (expected)", () => {
    const ctx = occasionContext({
      date: "2026-09-29",
      start: "08:00",
      kind: "other",
      place_name: "Halifax",
    })
    assert.equal(ctx.season, "early autumn light")
    assert.equal(ctx.timeOfDay, "morning")
    assert.equal(
      occasionContext({
        start: "08:00",
        kind: "dinner",
        place_name: "Halifax",
      }).timeOfDay,
      "morning"
    )
    assert.equal(
      occasionContext({
        start: "10:00",
        kind: "pool",
        place_name: "Atlantic",
      }).timeOfDay,
      "morning"
    )
    assert.equal(ctx.place, "set in Halifax on 2026-09-29")
    assert.equal(
      occasionContext({ place_name: "Halifax" }).place,
      "set in Halifax"
    )
    assert.notEqual(
      occasionContext({
        place_name: "Atlantic crossing",
        date: "2026-10-01",
      }).place,
      occasionContext({
        place_name: "Atlantic crossing",
        date: "2026-10-02",
      }).place
    )
    assert.match(ctx.composition, /that event filling the frame/)
    assert.doesNotMatch(ctx.composition, /landmark/)
    assert.equal(occasionContext(null).place, undefined)
    assert.equal(lib.contextFromSubject({ place_name: "Halifax", kind: "port" }).place, undefined)
  })

  it("occasion prompt puts the event first, not a harbour landmark (expected)", () => {
    const spec = catalog.ARTWORK_OF.occasions
    const row = {
      label: "Breakfast",
      kind: "other",
      exposure: "indoor",
      dress_code: "casual",
      date: "2026-09-29",
      start: "08:00",
      place_name: "Halifax",
    }
    const facts = lib.subjectFacts("occasions", row, spec)
    const ctx = occasionContext(row)
    const out = lib.derivePrompt(facts, styleOf("journal-watercolour"), ctx)
    assert.match(out.prompt, /^the event itself: Breakfast, every part of that name visible in the scene, as the main subject of the picture/)
    assert.match(out.prompt, /set in Halifax on 2026-09-29/)
    assert.match(out.prompt, /morning/)
    assert.match(out.prompt, /loose watercolour/)
    assert.doesNotMatch(out.prompt, /one landmark/)
    assert.doesNotMatch(out.prompt, /low horizon/)
    assert.doesNotMatch(out.prompt, /generous sky/)
  })

  it("an arbitrary unseen event still fills the form from its fields (expected)", () => {
    const spec = catalog.ARTWORK_OF.occasions
    const row = {
      label: "Stargazing on deck",
      kind: "other",
      exposure: "outdoor",
      dress_code: "casual",
      date: "2026-10-02",
      start: "21:00",
      place_name: "Atlantic",
    }
    const facts = lib.subjectFacts("occasions", row, spec)
    const ctx = occasionContext(row)
    const out = lib.derivePrompt(facts, styleOf("journal-watercolour"), ctx)
    assert.match(
      out.prompt,
      /^the event itself: Stargazing on deck, every part of that name visible in the scene, as the main subject of the picture/
    )
    assert.match(out.prompt, /set in Atlantic/)
    assert.match(out.prompt, /evening/)
    assert.match(out.prompt, /open air/)
    assert.doesNotMatch(out.prompt, /one landmark/)
    assert.doesNotMatch(out.prompt, /Breakfast/)
    assert.doesNotMatch(out.prompt, /Ashore/)
  })

  it("derivePrompt includes place when context names it (edge)", () => {
    const out = lib.derivePrompt(
      [{ name: "label", value: "Breakfast" }],
      styleOf("journal-watercolour"),
      { place: "Halifax", timeOfDay: "morning" }
    )
    assert.match(out.prompt, /Breakfast/)
    assert.match(out.prompt, /Halifax/)
    assert.match(out.prompt, /morning/)
    const without = lib.derivePrompt(
      [{ name: "label", value: "Breakfast" }],
      styleOf("journal-watercolour"),
      { timeOfDay: "morning" }
    )
    assert.equal(without.prompt.includes("Halifax"), false)
  })

  it("contextFromSubject yields the pinned Halifax prompt (expected)", () => {
    const ctx = lib.contextFromSubject(HALIFAX_ROW)
    assert.deepEqual(ctx, {
      season: "early autumn light",
      timeOfDay: "morning",
    })
    const facts = lib.subjectFacts("days", HALIFAX_ROW, DAYS_SPEC)
    const out = lib.derivePrompt(
      facts,
      styleOf("journal-watercolour"),
      ctx
    )
    assert.equal(out.prompt, HALIFAX_PROMPT)
  })

  it("skips an empty season (edge)", () => {
    const facts = lib.subjectFacts("days", HALIFAX_ROW, DAYS_SPEC)
    const out = lib.derivePrompt(
      facts,
      styleOf("journal-watercolour"),
      { season: "", timeOfDay: "evening" }
    )
    assert.match(out.prompt, /evening/)
    assert.doesNotMatch(out.prompt, /^,/)
  })

  it("without a facts list still returns a string (boundary)", () => {
    const out = lib.derivePrompt(null, null, null)
    assert.equal(typeof out.prompt, "string")
  })

  it("unknown fact names stay out of the prompt (edge)", () => {
    const facts = [{ name: "unknown_field", value: "x" }, { name: "kind", value: "rest" }]
    const out = lib.derivePrompt(facts, { palette: "bad" }, {})
    assert.doesNotMatch(out.prompt, /unknown_field/)
  })
})

describe("renderFact phrases", () => {
  it("maps known kinds and empty unmapped values (edge)", () => {
    assert.equal(lib.renderFact("exposure", "mixed"), "")
    assert.equal(lib.renderFact("kind", "drive"), "")
    assert.equal(lib.renderFact("kind", "show"), "a theatre interior")
    assert.equal(lib.renderFact("kind", "embark"), "a cruise terminal")
    assert.equal(lib.renderFact("kind", "transit"), "")
    assert.equal(lib.renderFact("name", "Citadel"), "Citadel")
    assert.equal(lib.renderFact("kind", "lunch"), "a harbour-side table")
    assert.equal(lib.renderFact("kind", "excursion"), "a shore excursion view")
    assert.equal(lib.renderFact("kind", "disembark"), "a cruise terminal")
    assert.equal(lib.renderFact("kind", "other"), "")
    assert.equal(lib.renderFact("date", "2026-09-29"), "")
    assert.equal(lib.renderFact("dress_code", "smart"), "smart")
  })

  it("wraps the occasion label as the picture subject (expected)", () => {
    assert.equal(
      lib.renderFact("label", "Breakfast"),
      "the event itself: Breakfast, every part of that name visible in the scene, as the main subject of the picture"
    )
    assert.equal(
      lib.renderFact("label", "Captain's dinner"),
      "the event itself: Captain's dinner, every part of that name visible in the scene, as the main subject of the picture"
    )
    assert.equal(lib.renderFact("label", ""), "")
    assert.equal(lib.renderFact("label", null), "")
    pack.fact_phrases.wrap_only = { mode: "wrap" }
    try {
      assert.equal(lib.renderFact("wrap_only", "Breakfast"), "Breakfast")
    } finally {
      delete pack.fact_phrases.wrap_only
    }
  })

  it("a slashed event name keeps every part of the name in the prompt (expected)", () => {
    assert.equal(
      lib.renderFact("label", "Pool / open deck"),
      "the event itself: Pool and open deck, every part of that name visible in the scene, as the main subject of the picture"
    )
    assert.equal(
      lib.renderFact("label", "Ashore / tender"),
      "the event itself: Ashore and tender, every part of that name visible in the scene, as the main subject of the picture"
    )
    const spec = catalog.ARTWORK_OF.occasions
    const facts = lib.subjectFacts(
      "occasions",
      { label: "Pool / open deck", kind: "pool", exposure: "outdoor" },
      spec
    )
    const out = lib.derivePrompt(facts, styleOf("journal-watercolour"), {})
    assert.match(out.prompt, /Pool and open deck/)
    assert.match(out.prompt, /every part of that name visible/)
    assert.match(out.prompt, /\bPool\b/)
    assert.match(out.prompt, /open deck/)
    assert.doesNotMatch(out.prompt, /Pool \/ open deck/)
    assert.doesNotMatch(out.prompt, /cruise/)
    assert.doesNotMatch(out.prompt, /sun deck/)
    assert.doesNotMatch(out.prompt, /ship's swimming pool/)
    assert.doesNotMatch(out.prompt, /a ship dining room/)
    assert.doesNotMatch(pack.negative, /hotel pool/)
    assert.doesNotMatch(pack.negative, /backyard pool/)
  })
})

describe("deriveBundleKey", () => {
  it("builds day4-halifax from day number and port slug (expected)", () => {
    assert.equal(
      lib.deriveBundleKey({
        date: "2026-09-29",
        place_name: "Halifax",
        trip_start: "2026-09-26",
      }),
      "day4-halifax"
    )
  })

  it("keeps an explicit bundle_key (edge)", () => {
    assert.equal(
      lib.deriveBundleKey({ bundle_key: "day4-halifax", place_name: "Other" }),
      "day4-halifax"
    )
  })
})

describe("copySubjectFacts and readPromptContext", () => {
  it("maps a get() Date to an ISO day (edge)", () => {
    const subject = {
      get(name) {
        if (name === "date") return new Date("2026-09-29T15:00:00Z")
        if (name === "place_name") return "Halifax"
        if (name === "country") return "Canada"
        if (name === "kind") return "port"
        return ""
      },
    }
    const merged = { subject_collection: "days" }
    lib.copySubjectFacts(merged, subject, DAYS_SPEC)
    assert.equal(merged.place_name, "Halifax")
    assert.equal(merged.date, "2026-09-29")
    assert.equal(merged.kind, "port")
  })

  it("on a null subject leaves facts unset (boundary)", () => {
    const merged = { subject_collection: "days" }
    lib.copySubjectFacts(merged, null, DAYS_SPEC)
    assert.equal(merged.place_name, undefined)
    const fromPlain = lib.copySubjectFacts(
      null,
      { place_name: "Halifax", date: new Date("2026-09-29T00:00:00Z") },
      DAYS_SPEC
    )
    assert.equal(fromPlain.place_name, "Halifax")
    assert.equal(fromPlain.date, "2026-09-29")
    const noFacts = lib.copySubjectFacts({}, { place_name: "Halifax" }, null)
    assert.equal(noFacts.place_name, undefined)
  })

  it("copies subjectKey fields and relation ids (edge)", () => {
    const spec = catalog.ARTWORK_OF.occasions
    const merged = lib.copySubjectFacts(
      {},
      {
        id: "occ1",
        label: "Breakfast",
        kind: "other",
        start: "08:00",
        day: { id: "day4xyz" },
        exposure: "indoor",
        dress_code: "casual",
      },
      spec
    )
    assert.equal(merged.label, "Breakfast")
    assert.equal(merged.kind, undefined)
    assert.equal(merged.exposure, "indoor")
    assert.equal(merged.dress_code, "casual")
    // copySubjectFacts copies facts UNION subjectKey. Since step 2.7 no
    // occasion key names `id`, so it no longer arrives here; pipeline/enqueue's
    // buildFacts sets `merged.id` for every subject regardless, which is where
    // the prompt's unique id comes from.
    assert.equal(merged.id, undefined)
    assert.equal(lib.getUniqueID({ ...merged, id: "occ1" }), "occ1")
    // `date` rides in on the parent merge, which has not run on this row, so
    // the first segment is empty here and filled on the real path.
    assert.equal(
      lib.subjectKey("occasions", merged, spec),
      "occasions:/08-00/breakfast"
    )
  })

  it("the parent merge copies port date and trip (expected)", () => {
    // enrichOccasionFromDay is gone (invariant I3): which parent, and which of
    // its fields fold into the facts, are ARTWORK_OF.occasions.parent slots,
    // and the merge itself is pipeline/load.js. Same assertions.
    const parentSpec = catalog.ARTWORK_OF.occasions.parent
    const mergeInto = (target, parent) => load.mergeParent(target, parent, parentSpec.merge)
    const merged = mergeInto(
      { label: "Breakfast" },
      { place_name: "Halifax", country: "Canada", date: "2026-09-29", trip: "trip1" }
    )
    assert.equal(merged.place_name, "Halifax")
    assert.equal(merged.country, "Canada")
    assert.equal(merged.date, "2026-09-29")
    assert.equal(merged.trip, "trip1")
    assert.deepEqual(mergeInto({ label: "x" }, null), { label: "x" })
    const fromGet = mergeInto(
      {},
      {
        get(name) {
          if (name === "place_name") return "Sydney"
          if (name === "date") return new Date("2026-09-29T00:00:00Z")
          if (name === "trip") return { id: "trip9" }
          return ""
        },
      }
    )
    assert.equal(fromGet.place_name, "Sydney")
    assert.equal(fromGet.date, "2026-09-29")
    assert.equal(fromGet.trip, "trip9")
  })

  it("readPromptContext takes body.context and survives bad JSON (error)", () => {
    assert.deepEqual(lib.readPromptContext(null), {})
    assert.equal(
      lib.readPromptContext({ context: { season: "winter" } }).season,
      "winter"
    )
    assert.deepEqual(lib.readPromptContext({ context: "{not json" }), {})
    assert.equal(
      lib.readPromptContext({ season: "spring", timeOfDay: "dusk" }).season,
      "spring"
    )
    assert.equal(
      lib.readPromptContext({ context: [], skinFamily: "paper" }).skinFamily,
      undefined
    )
  })
})
