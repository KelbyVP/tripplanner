/**
 * Seam 1 — caption voice pack JSON to JS twin (Brief 09).
 * Expected, edge, and error / boundary cases. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { writeFileSync, rmSync, existsSync } from "node:fs"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { spawnSync } from "node:child_process"
import { mkdtempSync } from "node:fs"
import { tmpdir } from "node:os"
import { repoRoot } from "../support/repo-root.js"
import {
  stableStringify,
  contentHash,
  comparePacks,
  validatePack,
  defaultPaths,
  loadJsonPack,
  loadJsPack,
  writeJsTwin,
} from "../../tools/sync-caption-voice.mjs"

const root = repoRoot()

function validPack(overrides = {}) {
  return {
    pack_version: "2026.08.1",
    prompt_version: 1,
    voice: {
      "journal-note": {
        speaker: "a woman writing one line in a travel journal",
        register: "plain, warm, specific, not marketing",
        form: "one sentence, 4 to 6 words, no clause pile",
        address: "we / the day / the water / the town. Never you. Never the reader.",
      },
    },
    // Total over the vocabulary pack's day kinds (Phase G / C43): a kind with
    // no slot is captioned in the default slot's voice with nothing going red.
    slots: {
      embark: "leaving",
      sea: "water",
      port: "one fact",
      disembark: "leaving the ship",
      drive: "the road",
      rest: "a still day",
    },
    default_slot: "port",
    nameless_passage: { sea: "at sea" },
    run_phrases: {
      sea: {
        single: "open water",
        first: "first swell",
        last: "last swell",
        middle: ["second night"],
        otherwise: "mid ocean",
      },
    },
    slot_phrases: { embark: "first night" },
    distinctive_stop_words: ["the", "and"],
    distinctive_generic_words: ["dinner", "show"],
    banned_prefix_stems: ["a day at", "a day in", "ashore in", "another day"],
    banned_anywhere_words: ["beautiful", "stunning", "unforgettable", "breathtaking"],
    max_words: 6,
    min_words: 4,
    max_chars: 28,
    target_words: [4, 6],
    providers: {
      "ollama-local": {
        model_id: "llama3.2:3b",
        license: "Llama 3.2 Community",
        device: "cpu",
      },
    },
    model_params: {
      max_tokens: 24,
      stop: ["\n"],
      temperature: 0.7,
      timeout_ms: 15000,
    },
    uniqueness: {
      word_ngram: 3,
      char_ngram: 4,
      word_jaccard_max: 0.34,
      char_jaccard_max: 0.55,
    },
    ...overrides,
  }
}

/**
 * Phase G / C43. Every refusal the voice pack's new tables can produce. The
 * slot table went total over the day kinds and four literal phrases moved out
 * of caption_lib.js, so the validator is now the only thing between a road-trip
 * day kind and a caption written in the cruise voice.
 */
function issues(overrides) {
  return validatePack(validPack(overrides)).issues.join("|")
}

describe("caption voice pack, Phase G tables", () => {
  it("refuses a day kind with no slot instruction (error)", () => {
    assert.match(
      issues({ slots: { embark: "leaving", sea: "water", port: "one fact" } }),
      /slots has no instruction for day kind disembark/
    )
    const blank = validPack()
    blank.slots.drive = "  "
    assert.match(
      validatePack(blank).issues.join("|"),
      /slots has no instruction for day kind drive/
    )
  })

  it("refuses a slot for a kind no column can hold (error)", () => {
    const extra = validPack()
    extra.slots.bicycle = "pedalling"
    assert.match(
      validatePack(extra).issues.join("|"),
      /slots names bicycle, which is not a day kind/
    )
  })

  it("refuses a default slot that names no slot (edge)", () => {
    assert.match(issues({ default_slot: "bicycle" }), /default_slot names no slot/)
  })

  it("refuses a phrase table that is not a table, or names no slot (edge)", () => {
    assert.match(issues({ nameless_passage: ["at sea"] }), /nameless_passage is not a table/)
    assert.match(issues({ slot_phrases: null }), /slot_phrases is not a table/)
    assert.match(
      issues({ nameless_passage: { bicycle: "spinning" } }),
      /nameless_passage names bicycle, which is not a slot/
    )
    assert.match(issues({ slot_phrases: { embark: "  " } }), /slot_phrases.embark is empty/)
  })

  it("refuses a run-phrase row that is short a phrase (error)", () => {
    assert.match(issues({ run_phrases: [] }), /run_phrases is not a table/)
    assert.match(
      issues({ run_phrases: { bicycle: {} } }),
      /run_phrases names bicycle, which is not a slot/
    )
    assert.match(
      issues({ run_phrases: { sea: { first: "a", last: "b", otherwise: "c", middle: [] } } }),
      /run_phrases.sea has no single phrase/
    )
    assert.match(
      issues({ run_phrases: { sea: { single: "a", first: "b", last: "c", otherwise: "d" } } }),
      /run_phrases.sea.middle is not a list/
    )
    assert.match(
      issues({
        run_phrases: {
          sea: { single: "a", first: "b", last: "c", otherwise: "d", middle: [""] },
        },
      }),
      /run_phrases.sea.middle holds an empty phrase/
    )
  })

  it("refuses a distinctive word list that is empty or unnormalized (edge)", () => {
    assert.match(
      issues({ distinctive_stop_words: [] }),
      /distinctive_stop_words is missing or empty/
    )
    assert.match(
      issues({ distinctive_generic_words: ["Dinner"] }),
      /distinctive_generic_words holds a word that is not a lowercase token/
    )
    assert.match(
      issues({ distinctive_stop_words: ["the", "the"] }),
      /distinctive_stop_words lists the twice/
    )
  })
})

describe("caption voice pack twin", () => {
  it("JSON and JS twin match (expected)", () => {
    const { jsonPath, jsPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    const jsPack = loadJsPack(jsPath)
    const result = comparePacks(jsonPack, jsPack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    assert.equal(jsonPack.pack_version, "2026.08.1")
    assert.equal(contentHash(jsonPack).length, 64)
    assert.equal(jsonPack.providers["ollama-local"].model_id, "llama3.2:3b")
  })

  it("sync-caption-voice exits 0 (expected)", () => {
    const r = spawnSync(
      process.execPath,
      [join(root, "host/tools/sync-caption-voice.mjs")],
      { encoding: "utf8" }
    )
    assert.equal(r.status, 0, r.stderr || r.stdout)
    assert.match(r.stdout, /OK sync-caption-voice/)
  })

  it("--write regenerates a twin that then matches (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-voice-"))
    try {
      const jsonPath = join(dir, "pack.json")
      const jsPath = join(dir, "twin.js")
      const pack = validPack()
      writeFileSync(jsonPath, JSON.stringify(pack, null, 2))
      writeJsTwin(pack, jsPath)
      const loaded = loadJsPack(jsPath)
      const result = comparePacks(pack, loaded)
      assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("pack_version drift fails and names the issue (error)", () => {
    const a = validPack({ pack_version: "2026.08.1" })
    const b = validPack({ pack_version: "2026.08.2" })
    const result = comparePacks(a, b)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /pack_version/.test(i)), result.issues.join("; "))
  })

  it("content-hash drift fails and names the issue (error)", () => {
    const a = validPack()
    const b = validPack({
      slots: { ...validPack().slots, port: "changed slot" },
    })
    const result = comparePacks(a, b)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /content hash/.test(i)), result.issues.join("; "))
  })

  it("missing twin fails with the file path (error)", () => {
    const missing = join(root, "host", "pb_hooks", "no-such-caption-voice-twin.js")
    assert.equal(existsSync(missing), false)
    const r = spawnSync(
      process.execPath,
      [join(root, "host/tools/sync-caption-voice.mjs")],
      {
        encoding: "utf8",
        env: { ...process.env, CAPTION_VOICE_JS: missing },
      }
    )
    assert.notEqual(r.status, 0)
    assert.match(r.stderr + r.stdout, /no-such-caption-voice-twin\.js/)
  })

  it("provider entry with no license fails (error)", () => {
    const pack = validPack({
      providers: { "ollama-local": { model_id: "llama3.2:3b", device: "cpu" } },
    })
    const result = validatePack(pack)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /license/.test(i)), result.issues.join("; "))
  })

  it("missing voice or slots fails (error)", () => {
    const noVoice = validatePack(validPack({ voice: null }))
    assert.equal(noVoice.ok, false)
    const noSlots = validatePack(validPack({ slots: null }))
    assert.equal(noSlots.ok, false)
  })

  it("missing pack fails (boundary)", () => {
    const result = validatePack(null)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /missing pack/.test(i)))
    assert.equal(validatePack("nope").ok, false)
  })

  it("null providers table and empty license (edge)", () => {
    const noProviders = validatePack(validPack({ providers: null }))
    assert.equal(noProviders.ok, true, noProviders.issues && noProviders.issues.join("; "))
    const emptyLicense = validatePack(
      validPack({
        providers: { "ollama-local": { model_id: "llama3.2:3b", license: "" } },
      })
    )
    assert.equal(emptyLicense.ok, false)
    const nullProvider = validatePack(
      validPack({
        providers: { "ollama-local": null },
      })
    )
    assert.equal(nullProvider.ok, false)
  })

  it("refuses a pack that drops model or uniqueness numbers (error)", () => {
    const noParams = validPack()
    delete noParams.model_params
    assert.match(validatePack(noParams).issues.join("|"), /model_params is missing/)
    const noUniq = validPack()
    delete noUniq.uniqueness
    assert.match(validatePack(noUniq).issues.join("|"), /uniqueness is missing/)
    const badTemp = validPack()
    badTemp.model_params = { ...badTemp.model_params, temperature: "warm" }
    assert.match(validatePack(badTemp).issues.join("|"), /temperature is not a number/)
    const badMax = validPack()
    badMax.uniqueness = { ...badMax.uniqueness, word_jaccard_max: null }
    assert.match(validatePack(badMax).issues.join("|"), /word_jaccard_max is not a number/)
  })

  it("stableStringify is exported (edge)", () => {
    assert.equal(stableStringify({ b: 1, a: 2 }), '{"a":2,"b":1}')
  })
})
