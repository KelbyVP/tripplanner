/**
 * Seam 3 — uniqueness, place opener, ngrams (Brief 09).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { DAY_DEFS } from "../../../kit/data/trips/reference-trip-data.js"
import { DAYS_SPEC, CROSSING_DAY, HALIFAX_DAY } from "./caption_fixture.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const lib = require(join(root, "host/pb_hooks/assets/caption_lib.js"))
const voice = require(join(root, "host/pb_hooks/caption_voice_pack.js"))

function check(text, ledger, selfKey) {
  return lib.uniquenessCheck(
    text,
    ledger || [],
    {
      voice: voice,
      spec: DAYS_SPEC,
      placeTokens: lib.placeTokens(HALIFAX_DAY, DAY_DEFS),
    },
    selfKey || "days:2026-09-28"
  )
}

describe("placeTokens and placeOpener", () => {
  it("The Halifax dawn fails after article strip (error)", () => {
    const tokens = lib.placeTokens(HALIFAX_DAY, DAY_DEFS)
    assert.equal(lib.placeOpener("The Halifax dawn.", tokens), true)
    const r = check("The Halifax dawn.")
    assert.equal(r.ok, false)
    assert.ok(r.reasons.some((x) => /place/.test(x)), r.reasons.join("; "))
  })

  it("New morning light passes — New is not a trip-wide token (expected)", () => {
    const tokens = lib.placeTokens(HALIFAX_DAY, DAY_DEFS)
    assert.equal(tokens.includes("new york"), true)
    assert.equal(tokens.includes("new"), false)
    assert.equal(lib.placeOpener("New morning light.", tokens), false)
    const r = check("New morning light here.")
    assert.equal(r.ok, true, r.reasons && r.reasons.join("; "))
  })

  it("Crossing swell fails on this-day split of Atlantic crossing (error)", () => {
    const tokens = lib.placeTokens(CROSSING_DAY, DAY_DEFS)
    assert.equal(tokens.includes("crossing"), true)
    assert.equal(lib.placeOpener("Crossing swell.", tokens), true)
    const r = lib.uniquenessCheck(
      "Crossing swell.",
      [],
      { voice: voice, spec: DAYS_SPEC, placeTokens: tokens },
      "days:2026-09-30"
    )
    assert.equal(r.ok, false)
    assert.ok(r.reasons.some((x) => /place/.test(x)))
  })

  it("drops this-day splits shorter than 4 letters (edge)", () => {
    const tokens = lib.placeTokens(
      { date: "2026-09-26", kind: "embark", place_name: "New York", country: "USA" },
      DAY_DEFS
    )
    assert.equal(tokens.includes("york"), true)
    assert.equal(tokens.includes("new"), false)
    assert.equal(tokens.includes("new york"), true)
  })
})

describe("bannedStem", () => {
  it("The stunning rock fails anywhere-word (error)", () => {
    assert.equal(lib.bannedStem("The stunning rock.", voice), true)
    const r = check("The stunning rock.")
    assert.equal(r.ok, false)
    assert.ok(r.reasons.some((x) => /anywhere|stunning/.test(x)))
  })

  it("starts with a day at fails prefix stem (error)", () => {
    assert.equal(lib.bannedStem("A day at sea.", voice), true)
    const r = check("A day at sea.")
    assert.equal(r.ok, false)
    assert.ok(r.reasons.some((x) => /prefix/.test(x)))
  })
})

describe("ngrams and jaccard", () => {
  it("jaccard is 0 when either set is empty (expected)", () => {
    assert.equal(lib.jaccard(new Set(), new Set(["a"])), 0)
    assert.equal(lib.jaccard(new Set(["a"]), new Set()), 0)
    assert.equal(lib.jaccard(new Set(), new Set()), 0)
  })

  it("word 3-grams empty when fewer than 3 words (expected)", () => {
    assert.equal(lib.wordNgrams("one two", 3).size, 0)
    assert.ok(lib.wordNgrams("one two three four", 3).size >= 1)
  })

  it("char 4-grams empty when fewer than 4 chars (expected)", () => {
    assert.equal(lib.charNgrams("abc", 4).size, 0)
    assert.ok(lib.charNgrams("abcd", 4).size >= 1)
  })

  it("identical sets have jaccard 1 (expected)", () => {
    const a = new Set(["x", "y"])
    assert.equal(lib.jaccard(a, new Set(["x", "y"])), 1)
  })
})

describe("ledgerRows", () => {
  it("skips empty text so Jaccard is not 0/0 (expected)", () => {
    const rows = [
      { subject_key: "days:2026-09-27", text: "", status: "requested", trip: "t1" },
      { subject_key: "days:2026-09-26", text: "We sat on the rail.", status: "approved", trip: "t1" },
    ]
    const kept = lib.ledgerRows(rows, "days:2026-09-28")
    assert.equal(kept.length, 1)
    assert.equal(kept[0].subject_key, "days:2026-09-26")
  })

  it("excludes the same subject_key (expected)", () => {
    const rows = [
      { subject_key: "days:2026-09-28", text: "The morning we went ashore.", status: "approved" },
      { subject_key: "days:2026-09-27", text: "The water is quiet now.", status: "approved" },
    ]
    const kept = lib.ledgerRows(rows, "days:2026-09-28")
    assert.equal(kept.length, 1)
    assert.equal(kept[0].subject_key, "days:2026-09-27")
  })

  it("drops superseded rejected failed (edge)", () => {
    const rows = [
      { subject_key: "a", text: "We sat on the rail.", status: "superseded" },
      { subject_key: "b", text: "We sat on the rail.", status: "rejected" },
      { subject_key: "c", text: "We sat on the rail.", status: "failed" },
      { subject_key: "d", text: "We sat on the rail.", status: "published" },
    ]
    assert.equal(lib.ledgerRows(rows, "self").length, 1)
  })
})

describe("uniquenessCheck", () => {
  it("Jaccard 1.0 vs another day fails (error)", () => {
    const ledger = [{ subject_key: "days:2026-09-27", text: "We sat on the rail.", status: "approved" }]
    const r = check("We sat on the rail.", ledger)
    assert.equal(r.ok, false)
    assert.ok(r.uniqueness_score >= 0.34)
  })

  it("one shared trigram on 5-word lines passes (expected)", () => {
    const ledger = [{ subject_key: "days:2026-09-27", text: "Cool mist on the rail.", status: "approved" }]
    const r = check("Warm mist on the quay.", ledger)
    assert.equal(r.ok, true, r.reasons && r.reasons.join("; "))
  })

  it("shared opening bigram fails (error)", () => {
    const ledger = [{ subject_key: "days:2026-09-27", text: "Cool mist on the rail.", status: "approved" }]
    const r = check("Cool mist over grey water.", ledger)
    assert.equal(r.ok, false)
    assert.ok(r.reasons.some((x) => /bigram/.test(x)), r.reasons.join("; "))
  })

  it("colliding sea-day pair fails uniqueness (error)", () => {
    const ledger = [{ subject_key: "days:2026-09-27", text: "A day at sea.", status: "approved" }]
    const r = check("A day at sea.", ledger, "days:2026-09-30")
    assert.equal(r.ok, false)
  })

  it("either side under 3 words yields word Jaccard 0 (expected)", () => {
    assert.equal(lib.jaccard(lib.wordNgrams("one two", 3), lib.wordNgrams("one two three four", 3)), 0)
  })

  it("loads voice pack when spec omits it (edge)", () => {
    const r = lib.uniquenessCheck("We sat on the rail.", [], {}, "days:x")
    assert.equal(r.ok, true, r.reasons && r.reasons.join("; "))
  })

  it("empty candidate fails (error)", () => {
    const r = check("   ")
    assert.equal(r.ok, false)
  })

  it("keeps landmark capitals on the stored line (expected)", () => {
    const r = lib.uniquenessCheck(
      "Midnight sun over Dalt Vila.",
      [],
      { voice: voice },
      "days:2026-10-10"
    )
    assert.equal(r.ok, true, r.reasons && r.reasons.join("; "))
    assert.equal(r.text, "Midnight sun over Dalt Vila.")
  })

  it("ignores quotes when judging, keeps them on the stored line (expected)", () => {
    const r = lib.uniquenessCheck(
      '"We sat on the rail."',
      [{ subject_key: "days:a", text: "We sat on the rail.", status: "approved" }],
      { voice: voice },
      "days:b"
    )
    assert.equal(r.ok, false)
    assert.ok(r.reasons.some((x) => /jaccard|bigram/.test(x)), r.reasons.join("; "))
    assert.equal(r.text, '"We sat on the rail."')
  })
})

describe("foreignPlaceTokens", () => {
  it("Hudson belongs to New York and fails on Halifax (expected)", () => {
    const ny = DAY_DEFS[0]
    const nyForeign = lib.foreignPlaceTokens(ny, DAY_DEFS)
    const hxForeign = lib.foreignPlaceTokens(HALIFAX_DAY, DAY_DEFS)
    assert.equal(nyForeign.includes("hudson"), false)
    assert.equal(hxForeign.includes("hudson"), true)
    const nyOk = lib.uniquenessCheck(
      "Golden light on the hudson.",
      [],
      { voice: voice, foreignTokens: nyForeign },
      "days:2026-09-26"
    )
    assert.equal(nyOk.ok, true, nyOk.reasons && nyOk.reasons.join("; "))
    const hxBad = lib.uniquenessCheck(
      "Golden light on the hudson.",
      [],
      { voice: voice, foreignTokens: hxForeign },
      "days:2026-09-28"
    )
    assert.equal(hxBad.ok, false)
    assert.ok(hxBad.reasons.includes("wrong place"), hxBad.reasons.join("; "))
  })

  it("the Rock belongs to Gibraltar and fails on Melilla (error)", () => {
    const gib = DAY_DEFS.find((d) => d.place_name === "Gibraltar")
    const mel = DAY_DEFS.find((d) => d.place_name === "Melilla")
    const gibOk = lib.uniquenessCheck(
      "Golden hour on the rock.",
      [],
      { voice: voice, foreignTokens: lib.foreignPlaceTokens(gib, DAY_DEFS) },
      "days:2026-10-07"
    )
    assert.equal(gibOk.ok, true, gibOk.reasons && gibOk.reasons.join("; "))
    const melBad = lib.uniquenessCheck(
      "Golden hour on the rock.",
      [],
      { voice: voice, foreignTokens: lib.foreignPlaceTokens(mel, DAY_DEFS) },
      "days:2026-10-09"
    )
    assert.equal(melBad.ok, false)
    assert.ok(melBad.reasons.includes("wrong place"), melBad.reasons.join("; "))
  })

  it("empty day yields no foreign tokens (edge)", () => {
    assert.deepEqual(lib.foreignPlaceTokens(null, null), [])
    const r = lib.uniquenessCheck(
      "We sat on the rail.",
      [],
      { voice: voice, foreignTokens: [] },
      "days:x"
    )
    assert.equal(r.ok, true, r.reasons && r.reasons.join("; "))
  })
})
