/**
 * Caption lib fallback branches (Brief 09). Empty / null / default paths.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { DAYS_SPEC, HALIFAX_ROW } from "./caption_fixture.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const lib = require(join(root, "host/pb_hooks/assets/caption_lib.js"))

describe("fallback branches", () => {
  it("null and empty inputs take the default path (error)", () => {
    assert.deepEqual(lib.subjectFacts("days", null, DAYS_SPEC), [])
    assert.deepEqual(lib.subjectFacts("days", {}, null), [])
    assert.equal(lib.subjectKey("days", null, null), "days:")
    assert.equal(lib.subjectKey(null, null, null), ":")
    assert.equal(lib.captionDayIndex("", "2026-09-28"), 0)
    assert.equal(lib.captionDayIndex("nope", "also-nope"), 0)
    assert.deepEqual(lib.climateWords(null), [])
    assert.deepEqual(lib.climateWords("wet"), [])
    assert.equal(lib.placeOpener("", []), false)
    assert.equal(lib.placeOpener("Hello there.", null), false)
    assert.equal(lib.punctuate(null).ok, false)
    assert.equal(lib.punctuate("").ok, false)
    assert.equal(lib.punctuate("\"Quoted line here\"").ok, true)
    assert.equal(lib.uniquenessCheck(null).ok, false)
    assert.equal(lib.uniquenessCheck("We sat on the rail.").ok, true)
    assert.equal(lib.ledgerRows(null, "x").length, 0)
    assert.equal(lib.lengthOk("We sat on the rail."), true)
    assert.equal(lib.lengthOk("x"), false)
    assert.equal(lib.nextStatusAllowed("nope", "approved"), false)
    assert.equal(lib.nextStatusAllowed("requested", "approved"), false)
    const filled = lib.fillCaptionCreate(
      { subject_collection: "days", subject_id: "d", role: "hero", date: "2026-09-28" },
      DAYS_SPEC,
      null,
      { facts_hash: "h", place_tokens: [], slot: "port", kind: "port", date: "2026-09-28" },
      null
    )
    assert.equal(filled.ok, true, (filled.errors || []).join("; "))
    const built = lib.buildWriterPrompt(null, null, null, null)
    assert.match(built.prompt, /handwritten/)
    const acc = lib.acceptGeneration("we sat on the rail", { date: "2026-09-28" }, null, null)
    assert.equal(acc.ok, true, (acc.reasons || []).join("; "))
    const ctx = lib.deriveContext({ row: null })
    assert.equal(typeof ctx.facts_hash, "string")
    assert.equal(lib.occasionTitle(null), "")
    assert.equal(lib.slotOf(null), "port")
    assert.equal(lib.stableStringify(null), "null")
    assert.equal(lib.stableStringify(1), "1")
    assert.deepEqual(lib.climateWords({ precip_likely: false, t_high_c: 10 }), ["cold"])
    assert.deepEqual(lib.climateWords({ t_high_c: 14 }), ["cool"])
    assert.deepEqual(lib.climateWords({ t_high_c: 20 }), ["mild"])
    assert.deepEqual(lib.climateWords({ t_high_c: 30 }), ["warm"])
    assert.deepEqual(lib.climateWords({ t_high_c: "x", port_tags: ["water"] }), ["warm", "harbour"])
    assert.deepEqual(lib.climateWords({ t_high_c: "x", port_tags: ["other"] }), ["warm"])
    assert.equal(lib.lengthOk("We sat on the rail.", { min_words: null, max_words: null, max_chars: null }), true)
    assert.equal(lib.lengthOk("We sat on the rail.", { min_words: 4, max_words: 6, max_chars: 28 }), true)
    assert.equal(lib.placeOpener("Old town walk today.", ["old town"]), true)
    assert.equal(lib.placeOpener("Hi.", ["halifax"]), false)
    const quoted = lib.punctuate("'A quiet morning here'")
    assert.equal(quoted.ok, true)
    const nl = lib.punctuate("We sat on the rail.\nMore")
    assert.equal(nl.text, "We sat on the rail.\nMore")
    const charHit = lib.uniquenessCheck(
      "The morning we went ashore.",
      [{ subject_key: "days:x", text: "The morning we went around.", status: "approved" }],
      { voice: { min_words: 4, max_words: 6, max_chars: 28 }, placeTokens: [] },
      "days:y"
    )
    assert.equal(typeof charHit.uniqueness_score, "number")
    assert.equal(lib.deriveContext({ row: { date: "2026-10-01", kind: "port" }, climate: {} }).season, "early autumn light")
    assert.equal(lib.deriveContext({ row: { date: "2026-12-01", kind: "port" }, climate: {} }).season, "winter light")
    assert.equal(lib.deriveContext({ row: { date: "2026-02-01", kind: "port" }, climate: {} }).season, "winter light")
    assert.equal(lib.deriveContext({ row: { date: "2026-03-01", kind: "port" }, climate: {} }).season, "spring light")
    assert.equal(lib.deriveContext({ row: { date: "2026-05-01", kind: "port" }, climate: {} }).season, "spring light")
    assert.equal(lib.deriveContext({ row: { date: "2026-06-01", kind: "port" }, climate: {} }).season, "summer light")
    assert.equal(lib.deriveContext({ row: { date: "2026-08-01", kind: "port" }, climate: {} }).season, "summer light")
    assert.equal(lib.subjectKey("days", { date: null }, { subjectKey: ["date"] }), "days:")
    assert.deepEqual(lib.wordNgrams("one two three four"), lib.wordNgrams("one two three four", 3))
    assert.ok(lib.charNgrams("abcd").has("abcd"))
    assert.equal(lib.jaccard(null, null), 0)
    assert.equal(lib.placeOpener("Hi there.", []), false)
    const exact = lib.uniquenessCheck("Hello.", [], {
      voice: { min_words: 1, max_words: 6, max_chars: 28, banned_prefix_stems: ["hello", ""] },
      placeTokens: [],
    })
    assert.equal(exact.ok, false)
    const filledZero = lib.fillCaptionCreate(
      {
        subject_collection: "days",
        subject_id: "d",
        role: "hero",
        date: "2026-09-28",
        attempt: 0,
      },
      DAYS_SPEC,
      { pack_version: "x", prompt_version: 1, providers: { "ollama-local": {} } },
      {},
      []
    )
    assert.equal(filledZero.ok, true)
    assert.equal(filledZero.attempt, 1)
    assert.equal(filledZero.model_id, "llama3.2:3b")
    assert.equal(filledZero.facts_hash, "")
    const accEmpty = lib.acceptGeneration("", { subject_key: "days:2026-09-28" }, [], null)
    assert.equal(accEmpty.ok, false)
    const ctxSigned = lib.deriveContext({
      row: { date: "2026-09-28", kind: "port" },
      factsPack: { by_date: { "2026-09-28": { signed: true, token: "wet granite" } } },
      climate: { t_high_c: 18 },
    })
    assert.equal(ctxSigned.distinctive, "mild")
    const ctxUnsigned = lib.deriveContext({
      row: { date: "2026-09-28", kind: "port" },
      factsPack: { by_date: { "2026-09-28": { signed: true, token: "" } } },
      climate: {},
    })
    assert.equal(ctxUnsigned.distinctive, "warm")
    const seaMissing = lib.placeTokens({ kind: "sea", place_name: "Atlantic crossing", country: "" }, null)
    assert.ok(seaMissing.includes("atlantic"))
    const builtEcho = lib.buildWriterPrompt(
      [],
      {
        kind: "sea",
        date: "2026-09-27",
        place_name: "Atlantic",
      },
      {
        voice: { "journal-note": { speaker: "us", register: "plain", form: "note", address: "none" } },
        slots: { sea: "A sea day." },
        banned_prefix_stems: ["a day at"],
      },
      [{ text: "We sat on the rail." }]
    )
    assert.match(builtEcho.prompt, /Place: Atlantic/)
    assert.match(builtEcho.prompt, /27 September 2026/)
    assert.equal(/A sea day/.test(builtEcho.prompt), false)
    assert.equal(/We sat on the rail/.test(builtEcho.prompt), false)
    assert.equal(/sea 1 of 1/.test(builtEcho.prompt), false)
    const complete = lib.provenanceComplete({
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      voice_version: "v",
      provider_id: "fake",
      model_id: "fake",
      seed: 0,
      params_json: "{}",
    })
    assert.equal(complete.ok, true)
  })
})
