/**
 * Seam 3 — writer prompt, snapshot hash, deriveContext (Brief 09).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { DAY_DEFS } from "../../../kit/data/trips/reference-trip-data.js"
import { repoRoot } from "../support/repo-root.js"
import {
  DAYS_SPEC,
  HALIFAX_DAY,
  HALIFAX_OCCASIONS,
  HALIFAX_CLIMATE,
  HALIFAX_PROMPT,
  HALIFAX_ROW,
} from "./caption_fixture.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const lib = require(join(root, "host/pb_hooks/assets/caption_lib.js"))
const voice = require(join(root, "host/pb_hooks/caption_voice_pack.js"))

describe("slotOf", () => {
  it("maps every day kind to its own slot (expected)", () => {
    // The four cruise kinds used to be the whole list and everything else fell
    // through to "port" (C43), so a driving day was captioned with the port
    // slot's instruction. The voice pack declares all six now.
    for (const kind of ["embark", "sea", "port", "disembark", "drive", "rest"]) {
      assert.equal(lib.slotOf(kind), kind)
    }
  })

  it("folds a kind no column can hold to the declared default (error)", () => {
    assert.equal(lib.slotOf("other"), lib.loadVoice().default_slot)
    assert.equal(lib.slotOf(""), lib.loadVoice().default_slot)
    assert.equal(lib.slotOf(null), lib.loadVoice().default_slot)
  })
})

describe("canonicalSnapshot and factsHash", () => {
  it("same snapshot twice yields the same hash (expected)", () => {
    const a = lib.canonicalSnapshot(HALIFAX_DAY, HALIFAX_OCCASIONS, HALIFAX_CLIMATE, "")
    const b = lib.canonicalSnapshot(HALIFAX_DAY, HALIFAX_OCCASIONS, HALIFAX_CLIMATE, "")
    assert.equal(lib.factsHash(a), lib.factsHash(b))
    assert.equal(lib.factsHash(a).length, 64)
  })

  it("occasion label edit changes the hash (expected)", () => {
    const base = lib.factsHash(lib.canonicalSnapshot(HALIFAX_DAY, HALIFAX_OCCASIONS, HALIFAX_CLIMATE, ""))
    const edited = HALIFAX_OCCASIONS.map((o, i) =>
      i === 0 ? { ...o, title: "Citadel walk" } : o
    )
    const next = lib.factsHash(lib.canonicalSnapshot(HALIFAX_DAY, edited, HALIFAX_CLIMATE, ""))
    assert.notEqual(base, next)
  })

  it("occasion delete changes the hash (expected)", () => {
    const base = lib.factsHash(lib.canonicalSnapshot(HALIFAX_DAY, HALIFAX_OCCASIONS, HALIFAX_CLIMATE, ""))
    const next = lib.factsHash(
      lib.canonicalSnapshot(HALIFAX_DAY, [HALIFAX_OCCASIONS[0]], HALIFAX_CLIMATE, "")
    )
    assert.notEqual(base, next)
  })

  it("occasion add sorts by start; same set is stable (expected)", () => {
    const shuffled = [HALIFAX_OCCASIONS[1], HALIFAX_OCCASIONS[0]]
    const a = lib.canonicalSnapshot(HALIFAX_DAY, shuffled, HALIFAX_CLIMATE, "")
    const b = lib.canonicalSnapshot(HALIFAX_DAY, HALIFAX_OCCASIONS, HALIFAX_CLIMATE, "")
    assert.equal(lib.factsHash(a), lib.factsHash(b))
    assert.deepEqual(
      a.occasions.map((o) => o.title),
      ["Old Town walk", "dinner"]
    )
  })

  it("swapping ids only changes the hash (expected)", () => {
    const swapped = [
      { id: "occ2", title: "Old Town walk", start: "10:00" },
      { id: "occ1", title: "dinner", start: "18:30" },
    ]
    const a = lib.factsHash(lib.canonicalSnapshot(HALIFAX_DAY, HALIFAX_OCCASIONS, HALIFAX_CLIMATE, ""))
    const b = lib.factsHash(lib.canonicalSnapshot(HALIFAX_DAY, swapped, HALIFAX_CLIMATE, ""))
    assert.notEqual(a, b)
  })

  it("empty occasion title and same-start sort (edge)", () => {
    assert.equal(lib.occasionTitle(null), "")
    assert.equal(lib.occasionTitle({}), "")
    const snap = lib.canonicalSnapshot(
      HALIFAX_DAY,
      [
        { id: "b", title: "two", start: "10:00" },
        { id: "a", title: "one", start: "10:00" },
      ],
      HALIFAX_CLIMATE,
      ""
    )
    assert.deepEqual(
      snap.occasions.map((o) => o.id),
      ["a", "b"]
    )
    const tied = lib.canonicalSnapshot(
      HALIFAX_DAY,
      [
        { id: "same", title: "x", start: "10:00" },
        { id: "same", title: "y", start: "10:00" },
      ],
      HALIFAX_CLIMATE,
      ""
    )
    assert.equal(tied.occasions.length, 2)
  })

  it("occasionTitle prefers label then kind (expected)", () => {
    assert.equal(lib.occasionTitle({ label: "Old Town walk", kind: "excursion" }), "Old Town walk")
    assert.equal(lib.occasionTitle({ label: "", kind: "dinner" }), "dinner")
    assert.equal(lib.occasionTitle({ kind: "show" }), "show")
  })
})

describe("deriveContext", () => {
  it("Halifax day index, climate, and sea-run of zero (expected)", () => {
    const ctx = lib.deriveContext({
      row: HALIFAX_DAY,
      tripStart: "2026-09-26",
      siblingDays: DAY_DEFS,
      climate: HALIFAX_CLIMATE,
      factsPack: { by_date: { "2026-09-28": { token: "", signed: false } } },
      occasions: HALIFAX_OCCASIONS,
    })
    assert.equal(ctx.day_index, 3)
    assert.equal(ctx.days_in_trip, 17)
    assert.equal(ctx.slot, "port")
    assert.deepEqual(ctx.climate, ["wet", "cool"])
    assert.equal(ctx.distinctive, "town walk")
    assert.equal(ctx.passage_run_index, 0)
    assert.equal(ctx.season, "early autumn light")
    assert.equal(typeof ctx.facts_hash, "string")
    assert.equal(ctx.facts_hash.length, 64)
  })

  it("crossing day is sea run 1 of 4 (expected)", () => {
    const ctx = lib.deriveContext({
      row: { date: "2026-09-30", kind: "sea", place_name: "Atlantic crossing", country: "" },
      tripStart: "2026-09-26",
      siblingDays: DAY_DEFS,
      climate: { t_high_c: 17, precip_likely: false, port_tags: [] },
      factsPack: { by_date: {} },
      occasions: [],
    })
    assert.equal(ctx.slot, "sea")
    assert.equal(ctx.passage_run_index, 1)
    assert.equal(ctx.passage_run_length, 4)
    assert.equal(ctx.passage_name, "Atlantic crossing")
    assert.equal(ctx.distinctive, "first swell")
  })

  it("covers remaining seasons (edge)", () => {
    assert.equal(
      lib.deriveContext({
        row: { date: "2026-11-01", kind: "port" },
        tripStart: "2026-11-01",
        siblingDays: [{ date: "2026-11-01", kind: "port" }],
        climate: {},
        factsPack: { by_date: {} },
        occasions: [],
      }).season,
      "late autumn light"
    )
    assert.equal(
      lib.deriveContext({
        row: { date: "2026-01-01", kind: "port" },
        tripStart: "2026-01-01",
        siblingDays: [],
        climate: {},
        factsPack: { by_date: {} },
        occasions: [],
      }).season,
      "winter light"
    )
    assert.equal(
      lib.deriveContext({
        row: { date: "2026-04-01", kind: "port" },
        tripStart: "2026-04-01",
        siblingDays: [],
        climate: {},
        factsPack: { by_date: {} },
        occasions: [],
      }).season,
      "spring light"
    )
    assert.equal(
      lib.deriveContext({
        row: { date: "2026-07-01", kind: "port" },
        tripStart: "2026-07-01",
        siblingDays: [],
        climate: {},
        factsPack: { by_date: {} },
        occasions: [],
      }).season,
      "summer light"
    )
    assert.equal(
      lib.deriveContext({
        row: { date: "2026-13-01", kind: "port" },
        tripStart: "2026-13-01",
        siblingDays: [],
        climate: {},
        factsPack: { by_date: {} },
        occasions: [],
      }).season,
      ""
    )
  })

  it("27 Sep is a sea run of 1 (edge)", () => {
    const ctx = lib.deriveContext({
      row: { date: "2026-09-27", kind: "sea", place_name: "Atlantic", country: "" },
      tripStart: "2026-09-26",
      siblingDays: DAY_DEFS,
      climate: {},
      factsPack: { by_date: {} },
      occasions: [],
    })
    assert.equal(ctx.passage_run_index, 1)
    assert.equal(ctx.passage_run_length, 1)
    assert.equal(ctx.distinctive, "open water")
  })
})

describe("deriveDistinctive", () => {
  it("takes content words from the first useful occasion title (expected)", () => {
    assert.equal(
      lib.deriveDistinctive({
        slot: "port",
        occasions: HALIFAX_OCCASIONS,
        placeTokens: ["canada", "halifax"],
        climate: ["wet", "cool"],
      }),
      "town walk"
    )
    assert.equal(
      lib.deriveDistinctive({
        slot: "port",
        occasions: [{ label: "Old Town walk", start: "10:00" }],
        placeTokens: ["canada", "halifax"],
        climate: ["wet", "cool"],
      }),
      "town walk"
    )
  })

  it("sea-run structure beats identical pool titles (expected)", () => {
    const pool = [{ id: "p", title: "Pool / open deck", start: "10:00" }]
    assert.equal(
      lib.deriveDistinctive({
        slot: "sea",
        passage_run_index: 1,
        passage_run_length: 4,
        occasions: pool,
        placeTokens: ["atlantic", "crossing"],
      }),
      "first swell"
    )
    assert.equal(
      lib.deriveDistinctive({
        slot: "sea",
        passage_run_index: 2,
        passage_run_length: 4,
        occasions: pool,
      }),
      "second night"
    )
    assert.equal(
      lib.deriveDistinctive({
        slot: "sea",
        passage_run_index: 3,
        passage_run_length: 4,
        occasions: pool,
      }),
      "third night"
    )
    assert.equal(
      lib.deriveDistinctive({
        slot: "sea",
        passage_run_index: 4,
        passage_run_length: 4,
        occasions: pool,
      }),
      "last swell"
    )
  })

  it("crossing days on the Escape calendar are four different strings (expected)", () => {
    const seen = new Set()
    for (const date of ["2026-09-30", "2026-10-01", "2026-10-02", "2026-10-03"]) {
      const ctx = lib.deriveContext({
        row: { date, kind: "sea", place_name: "Atlantic crossing", country: "" },
        tripStart: "2026-09-26",
        siblingDays: DAY_DEFS,
        climate: { t_high_c: 18, precip_likely: false, port_tags: [] },
        occasions: [{ title: "Pool / open deck", start: "10:00" }],
      })
      assert.ok(ctx.distinctive, date)
      assert.equal(seen.has(ctx.distinctive), false, ctx.distinctive)
      seen.add(ctx.distinctive)
    }
    assert.equal(seen.size, 4)
  })

  it("skips place-name words, generic titles, and prefix stems (edge)", () => {
    assert.equal(
      lib.deriveDistinctive({
        slot: "port",
        occasions: [
          { title: "Halifax stalls", start: "09:00" },
          { title: "dinner onboard", start: "18:30" },
        ],
        placeTokens: ["halifax"],
        climate: ["wet"],
      }),
      "stalls"
    )
    assert.equal(
      lib.deriveDistinctive({
        slot: "port",
        occasions: [
          { title: "dinner onboard", start: "18:00" },
          { title: "a day at rail", start: "19:00" },
          { title: "stunning rock", start: "19:30" },
          { title: "Citadel walk", start: "20:00" },
        ],
        placeTokens: [],
        climate: ["wet"],
      }),
      "citadel walk"
    )
    assert.equal(
      lib.deriveDistinctive({
        slot: "port",
        occasions: [{ title: "dinner onboard", start: "18:30" }],
        placeTokens: [],
        climate: ["wet", "cool"],
      }),
      "wet cool"
    )
  })

  it("embark, disembark, long sea run, and empty input (error)", () => {
    assert.equal(lib.deriveDistinctive({ slot: "embark", occasions: [] }), "first night")
    assert.equal(lib.deriveDistinctive({ slot: "disembark", occasions: [] }), "last morning")
    assert.equal(
      lib.deriveDistinctive({
        slot: "sea",
        passage_run_index: 4,
        passage_run_length: 6,
        occasions: [],
      }),
      "mid ocean"
    )
    assert.equal(lib.deriveDistinctive(null), "")
    assert.equal(
      lib.deriveDistinctive({
        slot: "port",
        occasions: [null, { title: "" }],
        climate: [],
      }),
      ""
    )
    assert.equal(
      lib.deriveDistinctive({
        slot: "port",
        occasions: [{ title: "quiet harbour market walk extra", start: "10:00" }],
        placeTokens: [],
        climate: [],
      }),
      "quiet harbour market walk"
    )
    assert.equal(lib.deriveDistinctive({ slot: "port", occasions: [], climate: [] }), "")
  })
})

describe("assembleCaption", () => {
  it("is not a writer (error)", () => {
    assert.equal(typeof lib.assembleCaption, "undefined")
  })
})

describe("buildWriterPrompt", () => {
  it("pins the Halifax frozen context string (expected)", () => {
    const facts = lib.subjectFacts("days", HALIFAX_ROW, DAYS_SPEC)
    const context = {
      slot: "port",
      kind: "port",
      date: "2026-09-28",
      day_index: 3,
      days_in_trip: 17,
      climate: ["wet", "cool"],
      distinctive: "",
      occasions: HALIFAX_OCCASIONS,
      place_tokens: ["canada", "halifax"],
      passage_run_index: 0,
      passage_run_length: 0,
    }
    const built = lib.buildWriterPrompt(facts, context, voice, [])
    assert.equal(built.prompt, HALIFAX_PROMPT)
    assert.equal(built.max_tokens, 24)
    assert.deepEqual(built.stop, ["\n"])
  })

  it("omits a field outside the allow list (expected)", () => {
    const row = { ...HALIFAX_ROW, booking_ref: "SECRET-99", traveler: "Kelby" }
    const facts = lib.subjectFacts("days", row, DAYS_SPEC)
    assert.equal(facts.some((f) => f.name === "booking_ref"), false)
    const built = lib.buildWriterPrompt(
      facts,
      {
        slot: "port",
        kind: "port",
        date: "2026-09-28",
        day_index: 3,
        climate: [],
        distinctive: "",
        occasions: [],
        place_tokens: [],
      },
      voice,
      []
    )
    assert.equal(/SECRET-99/.test(built.prompt), false)
    assert.equal(/Kelby/.test(built.prompt), false)
  })

  it("writer prompt names a sea day by place and date (edge)", () => {
    const built = lib.buildWriterPrompt(
      [],
      {
        kind: "sea",
        date: "2026-09-30",
        place_name: "Atlantic crossing",
      },
      null,
      []
    )
    assert.match(built.prompt, /Atlantic crossing/)
    assert.match(built.prompt, /30 September 2026/)
    assert.match(built.prompt, /do not mention the name of the place/)
    assert.match(built.prompt, /Write 4 to 6 words/)
    assert.match(built.prompt, /at most 28 characters/)
    assert.match(built.prompt, /----------------------------/)
    assert.match(built.prompt, /Do not write the month/)
    assert.match(built.prompt, /Landmarks that belong to this place are fine/)
    assert.match(built.prompt, /ending with a period/)
    assert.equal(/Exactly four/.test(built.prompt), false)
    assert.equal(/Four short words/.test(built.prompt), false)
    assert.equal(/sea 1 of 4/.test(built.prompt), false)
    assert.equal(/Vibe:/.test(built.prompt), false)
    assert.equal(/Start with We/.test(built.prompt), false)
  })

  it("omits formula fields the model should invent (edge)", () => {
    const built = lib.buildWriterPrompt(
      [],
      {
        kind: "port",
        date: "2026-09-28",
        place_name: "Halifax",
        country: "Canada",
        climate: ["wet"],
        distinctive: "wet granite",
      },
      voice,
      []
    )
    assert.match(built.prompt, /do not mention the name of the place/)
    assert.equal(/wet granite/.test(built.prompt), false)
    assert.equal(/day 3 of the trip/.test(built.prompt), false)
  })

  it("does not paste other days into the prompt (expected)", () => {
    const built = lib.buildWriterPrompt(
      [],
      {
        kind: "port",
        date: "2026-09-28",
        place_name: "Halifax",
        country: "Canada",
      },
      voice,
      [{ text: "We sat on the rail." }]
    )
    assert.equal(/We sat on the rail/.test(built.prompt), false)
  })

  it("retry attempt asks for a shorter different line (edge)", () => {
    const first = lib.buildWriterPrompt(
      [],
      { kind: "port", date: "2026-09-28", place_name: "Halifax", country: "Canada" },
      null,
      [],
      1
    )
    const retry = lib.buildWriterPrompt(
      [],
      { kind: "port", date: "2026-09-28", place_name: "Halifax", country: "Canada" },
      null,
      [],
      2
    )
    assert.equal(/Previous drafts/.test(first.prompt), false)
    assert.match(retry.prompt, /Previous drafts were rejected/)
    assert.match(retry.prompt, /The whole line must fit 28 characters/)
    assert.match(retry.prompt, /4 to 6 words/)
    assert.equal(/Exactly four/.test(retry.prompt), false)
    assert.notEqual(first.prompt, retry.prompt)
  })

  it("place and date cover sea, port-only, country-only, and empty (edge)", () => {
    const sea = lib.buildWriterPrompt([], { kind: "sea", date: "2026-09-27" }, null, [])
    assert.match(sea.prompt, /Place: at sea/)
    assert.match(sea.prompt, /27 September 2026/)
    const portOnly = lib.buildWriterPrompt([], { kind: "port", place_name: "Sydney", date: "2026-09-29" }, null, [])
    assert.match(portOnly.prompt, /Place: Sydney\n/)
    const countryOnly = lib.buildWriterPrompt([], { kind: "port", country: "Spain", date: "2026-10-08" }, null, [])
    assert.match(countryOnly.prompt, /Place: Spain/)
    const empty = lib.buildWriterPrompt(null, null, null, null)
    assert.match(empty.prompt, /Place: on holiday/)
    assert.equal(/Date:/.test(empty.prompt), false)
    const embark = lib.buildWriterPrompt(
      [],
      { kind: "embark", place_name: "New York", country: "USA", date: "2026-09-26" },
      null,
      []
    )
    assert.match(embark.prompt, /Place: New York, USA/)
    assert.equal(/feeling of leaving/.test(embark.prompt), false)
    const noSlot = lib.buildWriterPrompt(
      [],
      { kind: "port", date: "2026-09-28", place_name: "Halifax" },
      { min_words: 4, max_words: 6, max_chars: 28 },
      []
    )
    assert.equal(/Vibe:/.test(noSlot.prompt), false)
    const poolOnly = lib.buildWriterPrompt(
      [],
      {
        kind: "sea",
        date: "2026-09-27",
        occasions: [{ title: "Pool / open deck" }, { title: "Dinner onboard" }],
      },
      null,
      []
    )
    assert.equal(/Today:/.test(poolOnly.prompt), false)
    const emptyTitle = lib.buildWriterPrompt(
      [],
      {
        kind: "port",
        date: "2026-09-28",
        occasions: [{ title: "" }, null, { title: "Show" }],
      },
      null,
      []
    )
    assert.equal(/Today:/.test(emptyTitle.prompt), false)
    const junk = lib.buildWriterPrompt([], { date: "nope" }, null, [])
    assert.match(junk.prompt, /Date: nope/)
    const badMonth = lib.buildWriterPrompt([], { date: "2026-13-01" }, null, [])
    assert.match(badMonth.prompt, /Date: 2026-13-01/)
    const zeroDay = lib.buildWriterPrompt([], { date: "2026-09-00" }, null, [])
    assert.match(zeroDay.prompt, /Date: 2026-09-00/)
  })
})

describe("subjectKey", () => {
  it("is the day date not the stop (expected)", () => {
    assert.equal(lib.subjectKey("days", { date: "2026-09-30" }, DAYS_SPEC), "days:2026-09-30")
  })
})
