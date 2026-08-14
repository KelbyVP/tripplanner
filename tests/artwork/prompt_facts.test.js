/**
 * Seam 3a — fact phrases, subject key, derivePrompt (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import {
  DAYS_SPEC,
  HALIFAX_ROW,
  HALIFAX_CONTEXT,
  HALIFAX_PROMPT,
} from "./halifax_fixture.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const lib = require(join(root, "pb/pb_hooks/artwork_prompt_lib.js"))
const pack = require(join(root, "pb/pb_hooks/artwork_style_pack.js"))

function styleOf(name) {
  return pack.styles[name]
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
      ["port_name", "country", "kind", "date"]
    )
    assert.equal(facts[0].value, "Halifax")
  })

  it("skips empty null and undefined values (edge)", () => {
    const facts = lib.subjectFacts(
      "days",
      { port_name: "Halifax", country: "", kind: null, date: undefined },
      DAYS_SPEC
    )
    assert.deepEqual(facts, [{ name: "port_name", value: "Halifax" }])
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
        { country: "", port_name: "Atlantic crossing", kind: "sea" },
        DAYS_SPEC
      ),
      "days:/atlantic-crossing"
    )
    assert.equal(
      lib.subjectKey(
        "days",
        { country: "", port_name: "Atlantic", kind: "sea" },
        DAYS_SPEC
      ),
      "days:/atlantic"
    )
  })

  it("accents and spaces become an ASCII slug, stable (edge)", () => {
    const row = { country: "Portugal", port_name: "Ponta Delgada" }
    assert.equal(
      lib.subjectKey("days", row, DAYS_SPEC),
      "days:portugal/ponta-delgada"
    )
    const accented = { country: "Portugal", port_name: "São Miguel" }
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

  it("occasion kind and exposure phrases (edge)", () => {
    const spec = {
      roles: ["card"],
      facts: ["label", "kind", "exposure", "dress_code"],
      subjectKey: ["kind"],
    }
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
    const out = lib.derivePrompt(facts, styleOf("journal-ink-wash"), {
      timeOfDay: "evening",
    })
    assert.match(out.prompt, /Captain's dinner/)
    assert.match(out.prompt, /a ship dining room/)
    assert.match(out.prompt, /interior light/)
    const outdoor = lib.subjectFacts(
      "occasions",
      { kind: "pool", exposure: "outdoor" },
      spec
    )
    const pool = lib.derivePrompt(
      outdoor,
      styleOf("journal-ink-wash"),
      {}
    )
    assert.match(pool.prompt, /a sun deck/)
    assert.match(pool.prompt, /open air/)
  })

  it("sea day with no port_name has no empty fragment and no double comma (edge)", () => {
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
    assert.equal(lib.renderFact("port_name", null), "")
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
})

describe("deriveBundleKey", () => {
  it("builds day4-halifax from day number and port slug (expected)", () => {
    assert.equal(
      lib.deriveBundleKey({
        date: "2026-09-29",
        port_name: "Halifax",
        trip_start: "2026-09-26",
      }),
      "day4-halifax"
    )
  })

  it("keeps an explicit bundle_key (edge)", () => {
    assert.equal(
      lib.deriveBundleKey({ bundle_key: "day4-halifax", port_name: "Other" }),
      "day4-halifax"
    )
  })
})

describe("copySubjectFacts and readPromptContext", () => {
  it("maps a get() Date to an ISO day (edge)", () => {
    const subject = {
      get(name) {
        if (name === "date") return new Date("2026-09-29T15:00:00Z")
        if (name === "port_name") return "Halifax"
        if (name === "country") return "Canada"
        if (name === "kind") return "port"
        return ""
      },
    }
    const merged = { subject_collection: "days" }
    lib.copySubjectFacts(merged, subject, DAYS_SPEC)
    assert.equal(merged.port_name, "Halifax")
    assert.equal(merged.date, "2026-09-29")
    assert.equal(merged.kind, "port")
  })

  it("on a null subject leaves facts unset (boundary)", () => {
    const merged = { subject_collection: "days" }
    lib.copySubjectFacts(merged, null, DAYS_SPEC)
    assert.equal(merged.port_name, undefined)
    const fromPlain = lib.copySubjectFacts(
      null,
      { port_name: "Halifax", date: new Date("2026-09-29T00:00:00Z") },
      DAYS_SPEC
    )
    assert.equal(fromPlain.port_name, "Halifax")
    assert.equal(fromPlain.date, "2026-09-29")
    const noFacts = lib.copySubjectFacts({}, { port_name: "Halifax" }, null)
    assert.equal(noFacts.port_name, undefined)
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
