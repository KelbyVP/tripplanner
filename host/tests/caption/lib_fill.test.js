/**
 * Seam 3 — fillCaptionCreate, seed, provenance, override (Brief 09).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { DAYS_SPEC, HALIFAX_ROW, HALIFAX_OCCASIONS, HALIFAX_CLIMATE } from "./caption_fixture.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const lib = require(join(root, "host/pb_hooks/assets/caption_lib.js"))
const voice = require(join(root, "host/pb_hooks/caption_voice_pack.js"))

const CONTEXT = {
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
  facts_hash: "abc",
  season: "early autumn light",
}

describe("seedFor", () => {
  it("same inputs twice yield the same uint32 (expected)", () => {
    const a = lib.seedFor("days:2026-09-28", "hero", "deadbeef", 1)
    const b = lib.seedFor("days:2026-09-28", "hero", "deadbeef", 1)
    assert.equal(a, b)
    assert.equal(a >>> 0, a)
  })

  it("raised attempt yields a different seed (expected)", () => {
    const a = lib.seedFor("days:2026-09-28", "hero", "deadbeef", 1)
    const b = lib.seedFor("days:2026-09-28", "hero", "deadbeef", 2)
    assert.notEqual(a, b)
  })
})

describe("fillCaptionCreate", () => {
  it("derived path stamps requested and eight provenance fields (expected)", () => {
    const filled = lib.fillCaptionCreate(HALIFAX_ROW, DAYS_SPEC, voice, CONTEXT, [])
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.status, "requested")
    assert.equal(filled.prompt_source, "derived")
    assert.equal(filled.subject_key, "days:2026-09-28")
    assert.equal(filled.role, "hero")
    assert.equal(typeof filled.prompt, "string")
    assert.equal(filled.prompt_hash.length, 64)
    assert.equal(filled.prompt_version, 9)
    assert.equal(filled.voice_version, "2026.08.1")
    assert.equal(filled.provider_id, "ollama-local")
    assert.equal(filled.model_id, "llama3.2:3b")
    assert.equal(typeof filled.seed, "number")
    assert.ok(filled.params_json)
    const prov = lib.provenanceComplete(filled)
    assert.equal(prov.ok, true, prov.missing && prov.missing.join(", "))
  })

  it("raised attempt restamps the prompt for a shorter retry (edge)", () => {
    const first = lib.fillCaptionCreate(HALIFAX_ROW, DAYS_SPEC, voice, CONTEXT, [])
    const retry = lib.fillCaptionCreate(
      { ...HALIFAX_ROW, attempt: 2 },
      DAYS_SPEC,
      voice,
      CONTEXT,
      []
    )
    assert.equal(first.ok, true)
    assert.equal(retry.ok, true)
    assert.equal(/Previous drafts/.test(first.prompt), false)
    assert.match(retry.prompt, /Previous drafts were rejected/)
    assert.match(retry.prompt, /The whole line must fit 28 characters/)
    assert.notEqual(first.prompt_hash, retry.prompt_hash)
    assert.notEqual(first.seed, retry.seed)
  })

  it("override that passes starts at approved (expected)", () => {
    const filled = lib.fillCaptionCreate(
      { ...HALIFAX_ROW, prompt_override: "We sat on the rail." },
      DAYS_SPEC,
      voice,
      CONTEXT,
      []
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.status, "approved")
    assert.equal(filled.prompt_source, "override")
    assert.equal(filled.text, "We sat on the rail.")
    assert.equal(filled.text_raw, "We sat on the rail.")
    assert.equal(filled.provider_id, "none")
    assert.equal(filled.model_id, "kelby-override")
    assert.match(filled.params_json, /override/)
    assert.equal(filled.prompt, "We sat on the rail.")
    assert.equal(/Write one handwritten/.test(filled.prompt), false)
    const prov = lib.provenanceComplete(filled)
    assert.equal(prov.ok, true, prov.missing && prov.missing.join(", "))
  })

  it("override with --hold starts at review (edge)", () => {
    const filled = lib.fillCaptionCreate(
      { ...HALIFAX_ROW, prompt_override: "We sat on the rail.", hold: true },
      DAYS_SPEC,
      voice,
      CONTEXT,
      []
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.status, "review")
  })

  it("override that fails uniqueness is a create-time reject (error)", () => {
    const filled = lib.fillCaptionCreate(
      { ...HALIFAX_ROW, prompt_override: "The Halifax dawn." },
      DAYS_SPEC,
      voice,
      CONTEXT,
      []
    )
    assert.equal(filled.ok, false)
    assert.ok(filled.errors && filled.errors.length >= 1)
  })

  it("null row fails (error)", () => {
    const filled = lib.fillCaptionCreate(null, DAYS_SPEC, voice, CONTEXT, [])
    assert.equal(filled.ok, false)
  })

  it("unknown role fails (error)", () => {
    const filled = lib.fillCaptionCreate(
      { ...HALIFAX_ROW, role: "postcard" },
      DAYS_SPEC,
      voice,
      CONTEXT,
      []
    )
    assert.equal(filled.ok, false)
  })
})

describe("nextStatusAllowed", () => {
  it("copies artwork plus caption-only pairs (expected)", () => {
    assert.equal(lib.nextStatusAllowed("requested", "generating"), true)
    assert.equal(lib.nextStatusAllowed("generating", "approved"), true)
    assert.equal(lib.nextStatusAllowed("requested", "approved"), false)
    assert.equal(lib.nextStatusAllowed("review", "requested"), true)
    assert.equal(lib.nextStatusAllowed("approved", "superseded"), true)
    assert.equal(lib.nextStatusAllowed("approved", "published"), true)
    assert.equal(lib.nextStatusAllowed("nope", "requested"), false)
  })
})

describe("acceptGeneration", () => {
  it("keeps the model line as written (expected)", () => {
    const r = lib.acceptGeneration("we sat on the rail.", HALIFAX_ROW, [], voice)
    assert.equal(r.ok, true, r.reasons && r.reasons.join("; "))
    assert.equal(r.text, "we sat on the rail.")
  })

  it("rejects a place opener (error)", () => {
    const r = lib.acceptGeneration("The Halifax dawn", HALIFAX_ROW, [], voice)
    assert.equal(r.ok, false)
  })
})

describe("provenanceComplete", () => {
  it("sha256WithBackend uses $security then throws (error)", () => {
    assert.equal(lib.sha256WithBackend("x", { security: { sha256: () => "abc" } }), "abc")
    assert.throws(() => lib.sha256WithBackend("x", {}), /sha256 unavailable/)
    assert.throws(() => lib.sha256WithBackend("x", { security: {} }), /sha256 unavailable/)
    assert.throws(() => lib.sha256WithBackend("x", { node: false }), /sha256 unavailable/)
  })

  it("names missing fields (error)", () => {
    const r = lib.provenanceComplete({ prompt: "x" })
    assert.equal(r.ok, false)
    assert.ok(r.missing.includes("prompt_hash"))
    assert.ok(r.missing.includes("seed"))
  })
})
