/**
 * Seam 3 — punctuate, length, climate, day index (Brief 09).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const lib = require(join(root, "host/pb_hooks/assets/caption_lib.js"))

describe("punctuate", () => {
  it("does not rewrite the model line (expected)", () => {
    const r = lib.punctuate("Midnight sun over Dalt Vila.")
    assert.equal(r.ok, true)
    assert.equal(r.text, "Midnight sun over Dalt Vila.")
  })

  it("does not sentence-case or append a period (expected)", () => {
    const r = lib.punctuate("the morning we went ashore")
    assert.equal(r.ok, true)
    assert.equal(r.text, "the morning we went ashore")
  })

  it("does not lowercase later letters (expected)", () => {
    const r = lib.punctuate("THE WATER IS QUIET")
    assert.equal(r.ok, true)
    assert.equal(r.text, "THE WATER IS QUIET")
  })

  it("leaves quotes and a second sentence (edge)", () => {
    const quoted = lib.punctuate('"Dalt Vila at dusk."')
    assert.equal(quoted.ok, true)
    assert.equal(quoted.text, '"Dalt Vila at dusk."')
    const two = lib.punctuate("We sat on the rail. Then tea.")
    assert.equal(two.text, "We sat on the rail. Then tea.")
  })

  it("trims ends only (edge)", () => {
    const r = lib.punctuate("  We sat on the rail.  ")
    assert.equal(r.ok, true)
    assert.equal(r.text, "We sat on the rail.")
  })

  it("fails on empty or whitespace (error)", () => {
    assert.equal(lib.punctuate("").ok, false)
    assert.equal(lib.punctuate("   \n").ok, false)
    assert.equal(lib.punctuate(null).ok, false)
  })
})

describe("lengthOk", () => {
  const voice = require(join(root, "host/pb_hooks/caption_voice_pack.js"))

  it("accepts five words under 28 chars (expected)", () => {
    assert.equal(lib.lengthOk("We sat on the rail.", voice), true)
    assert.equal("We sat on the rail.".length, 19)
  })

  it("rejects 3 words (error)", () => {
    assert.equal(lib.lengthOk("The quiet water.", voice), false)
  })

  it("rejects 7 words (error)", () => {
    assert.equal(lib.lengthOk("We sat on the quiet rail now.", voice), false)
  })

  it("rejects 29 characters (error)", () => {
    const text = "Wet cool morning light now."
    assert.equal(text.length, 27)
    const long = "Wet cool mornings light now."
    assert.equal(long.length, 28)
    const over = "Wet cool mornings lights now."
    assert.ok(over.length >= 29)
    assert.equal(lib.lengthOk(over, voice), false)
  })
})

describe("climateWords", () => {
  it("Halifax band is wet cool (expected)", () => {
    assert.deepEqual(
      lib.climateWords({
        t_low_c: 8,
        t_high_c: 15,
        precip_likely: true,
        port_tags: [],
      }),
      ["wet", "cool"]
    )
  })

  it("caps at two words and never emits a digit (edge)", () => {
    const words = lib.climateWords({
      t_low_c: 18,
      t_high_c: 24,
      precip_likely: true,
      port_tags: ["water"],
    })
    assert.deepEqual(words, ["wet", "warm"])
    assert.equal(words.join(" ").includes("24"), false)
    assert.equal(words.join(" ").includes("°"), false)
  })

  it("water tag fills a free slot (edge)", () => {
    assert.deepEqual(
      lib.climateWords({
        t_low_c: 18,
        t_high_c: 24,
        precip_likely: false,
        port_tags: ["water"],
      }),
      ["warm", "harbour"]
    )
  })

  it("temp bands: cold cool mild warm (expected)", () => {
    assert.deepEqual(lib.climateWords({ t_high_c: 12, precip_likely: false, port_tags: [] }), ["cold"])
    assert.deepEqual(lib.climateWords({ t_high_c: 13, precip_likely: false, port_tags: [] }), ["cool"])
    assert.deepEqual(lib.climateWords({ t_high_c: 22, precip_likely: false, port_tags: [] }), ["mild"])
    assert.deepEqual(lib.climateWords({ t_high_c: 23, precip_likely: false, port_tags: [] }), ["warm"])
  })

  it("missing band returns empty (boundary)", () => {
    assert.deepEqual(lib.climateWords(null), [])
    assert.deepEqual(lib.climateWords({}), ["warm"])
  })
})

describe("captionDayIndex", () => {
  it("Halifax is day 3 (expected)", () => {
    assert.equal(lib.captionDayIndex("2026-09-26", "2026-09-28"), 3)
  })

  it("does not import artwork_prompt_lib (expected)", () => {
    const src = readFileSync(join(root, "host/pb_hooks/assets/caption_lib.js"), "utf8")
    assert.equal(/require\(\s*["'].*artwork_prompt/.test(src), false)
    assert.equal(/require\(\s*["'].*catalog/.test(src), false)
  })

  it("bad dates return 0 (error)", () => {
    assert.equal(lib.captionDayIndex("", "2026-09-28"), 0)
    assert.equal(lib.captionDayIndex("2026-09-26", "nope"), 0)
    assert.equal(lib.captionDayIndex(null, null), 0)
  })
})
