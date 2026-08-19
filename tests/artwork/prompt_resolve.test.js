/**
 * Seam 3b — resolvePrompt, hash, seed, validate, status (Brief 08).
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

const LEGAL = [
  ["requested", "generating"],
  ["requested", "failed"],
  ["generating", "review"],
  ["generating", "approved"],
  ["generating", "failed"],
  ["generating", "requested"],
  ["review", "approved"],
  ["review", "rejected"],
  ["approved", "published"],
  ["published", "superseded"],
]

const STATUSES = [
  "requested",
  "generating",
  "review",
  "approved",
  "published",
  "rejected",
  "failed",
  "superseded",
]

function styleOf(name) {
  return pack.styles[name]
}

const FULL_PROV = {
  prompt: "p",
  prompt_hash: "h",
  prompt_version: 1,
  style_version: "2026.08.1",
  provider_id: "sdxl-comfyui",
  model_id: "ckpt",
  seed: 1,
  params_json: '{"seed":1,"steps":20}',
  source_media: [],
  input_sha256: "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
}

describe("resolvePrompt (K8)", () => {
  it("prompt_override wins and source is override (expected)", () => {
    const out = lib.resolvePrompt(
      { ...HALIFAX_ROW, prompt_override: "hand written harbour" },
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(out.source, "override")
    assert.equal(out.prompt, "hand written harbour")
    assert.equal(out.negative, pack.negative)
  })

  it("curated key present, no override, source is curated (expected)", () => {
    const style = styleOf("journal-watercolour")
    const curated = {
      "days:canada/halifax": "curated halifax postcard",
    }
    const out = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      style,
      HALIFAX_CONTEXT,
      { ...pack, curated }
    )
    assert.equal(out.source, "curated")
    assert.equal(out.prompt, "curated halifax postcard")
  })

  it("neither present, source is derived (expected)", () => {
    const out = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(out.source, "derived")
    assert.equal(out.prompt, HALIFAX_PROMPT)
  })

  it("curated key is built from the subject when subject_key is absent (edge)", () => {
    const out = lib.resolvePrompt(
      {
        subject_collection: "days",
        country: "Canada",
        place_name: "Halifax",
        kind: "port",
        role: "postcard",
      },
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      {},
      { ...pack, curated: { "days:canada/halifax": "from-key" } }
    )
    assert.equal(out.source, "curated")
    assert.equal(out.prompt, "from-key")
  })

  it("pack with no curated table derives (edge)", () => {
    const out = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT,
      { negative: "neg-only" }
    )
    assert.equal(out.source, "derived")
    assert.equal(out.negative, "neg-only")
  })

  it("empty curated value falls through to derived (boundary)", () => {
    const out = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      {},
      { negative: "n", curated: { "days:canada/halifax": "" } }
    )
    assert.equal(out.source, "derived")
  })

  it("uses derived.negative when pack.negative is empty (edge)", () => {
    const out = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT,
      { negative: "", curated: {} }
    )
    assert.equal(out.source, "derived")
    assert.equal(out.negative, pack.negative)
  })

  it("merged facts put Halifax and harbour in the prompt (expected)", () => {
    const merged = {
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
    }
    const out = lib.resolvePrompt(
      merged,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      null
    )
    assert.equal(out.source, "derived")
    assert.match(out.prompt, /Halifax/)
    assert.match(out.prompt, /harbour/)
  })

  it("context season appears when supplied (edge)", () => {
    const withCtx = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.match(withCtx.prompt, /early autumn light/)
    const noCtx = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour")
    )
    assert.match(noCtx.prompt, /Halifax/)
    assert.doesNotMatch(noCtx.prompt, /early autumn light/)
  })

  it("null row still returns a prompt string (boundary)", () => {
    const fromNull = lib.resolvePrompt(
      null,
      DAYS_SPEC,
      styleOf("journal-watercolour")
    )
    assert.equal(typeof fromNull.prompt, "string")
  })
})

describe("promptHash and seedFor", () => {
  it("key-order independence (edge)", () => {
    const a = lib.promptHash("p", "n")
    const b = lib.promptHash("p", "n")
    assert.equal(a, b)
    assert.equal(a.length, 64)
    assert.notEqual(lib.promptHash("p", "n"), lib.promptHash("n", "p"))
  })

  it("same inputs twice give the same uint32 (edge)", () => {
    const a = lib.seedFor("days:canada/halifax", "postcard", "abc", 1)
    const b = lib.seedFor("days:canada/halifax", "postcard", "abc", 1)
    assert.equal(a, b)
    assert.equal(Number.isInteger(a), true)
    assert.ok(a >= 0 && a <= 0xffffffff)
  })

  it("raised attempt gives a different uint32 (edge)", () => {
    const a = lib.seedFor("days:canada/halifax", "postcard", "abc", 1)
    const b = lib.seedFor("days:canada/halifax", "postcard", "abc", 2)
    assert.notEqual(a, b)
  })

  it("stableStringify walks arrays (edge)", () => {
    const a = lib.stableStringify([{ z: 1, a: 2 }, "x"])
    const b = lib.stableStringify([{ a: 2, z: 1 }, "x"])
    assert.equal(a, b)
    assert.equal(lib.stableStringify(null), "null")
  })

  it("sha256Bytes hashes bytes and is empty for missing input (edge)", () => {
    assert.equal(lib.sha256Bytes(null), "")
    assert.equal(lib.sha256Bytes(new Uint8Array(0)), "")
    const hex = lib.sha256Bytes(new Uint8Array([1, 2, 3]))
    assert.equal(hex.length, 64)
    assert.equal(hex, lib.sha256Bytes(Buffer.from([1, 2, 3])))
  })

  it("sha256WithBackend covers node, security, and missing backends (error)", () => {
    const viaNode = lib.sha256WithBackend("hi", { node: true })
    assert.equal(viaNode.length, 64)
    const viaSec = lib.sha256WithBackend("hi", {
      node: false,
      security: { sha256: (t) => "sec-" + t },
    })
    assert.equal(viaSec, "sec-hi")
    assert.throws(
      () => lib.sha256WithBackend("hi", { node: false, security: null }),
      /sha256 unavailable/
    )
  })

  it("sha256Hex sees a global $security object (edge)", () => {
    global.$security = { sha256: (t) => "sec-" + t }
    try {
      const hash = lib.promptHash("p", "n")
      assert.equal(typeof hash, "string")
      assert.ok(hash.length >= 3)
    } finally {
      delete global.$security
    }
  })
})

describe("validateRequest", () => {
  it("Halifax request is ok (expected)", () => {
    const result = lib.validateRequest(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour")
    )
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
  })

  it("unknown collection errors, no throw (error)", () => {
    const result = lib.validateRequest(
      { ...HALIFAX_ROW, subject_collection: "places" },
      DAYS_SPEC,
      styleOf("journal-watercolour")
    )
    assert.equal(result.ok, false)
    assert.ok(result.errors.length >= 1)
  })

  it("role outside spec.roles errors (error)", () => {
    const result = lib.validateRequest(
      { ...HALIFAX_ROW, role: "banner" },
      DAYS_SPEC,
      styleOf("journal-watercolour")
    )
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /role/.test(e)))
  })

  it("null row and undefined row error, no throw (boundary)", () => {
    const a = lib.validateRequest(null, DAYS_SPEC, styleOf("journal-watercolour"))
    const b = lib.validateRequest(undefined, DAYS_SPEC, styleOf("journal-watercolour"))
    assert.equal(a.ok, false)
    assert.equal(b.ok, false)
    assert.ok(a.errors.length >= 1)
    assert.ok(b.errors.length >= 1)
  })

  it("empty subject_id and empty resolved prompt are named (error)", () => {
    const noId = lib.validateRequest(
      { ...HALIFAX_ROW, subject_id: "" },
      DAYS_SPEC,
      styleOf("journal-watercolour")
    )
    assert.equal(noId.ok, false)
    assert.ok(noId.errors.some((e) => /subject_id/.test(e)))
    const empty = lib.validateRequest(
      {
        subject_collection: "days",
        subject_id: "x",
        role: "postcard",
      },
      DAYS_SPEC,
      { medium: "", composition: "", line: "", palette: [] }
    )
    assert.equal(empty.ok, false)
    assert.ok(empty.errors.some((e) => /prompt/.test(e)))
  })

  it("no spec roles still errors (error)", () => {
    const result = lib.validateRequest(HALIFAX_ROW, null, styleOf("journal-watercolour"))
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /role/.test(e)))
  })
})

describe("nextStatusAllowed", () => {
  it("every legal pair is true (expected)", () => {
    for (const [from, to] of LEGAL) {
      assert.equal(lib.nextStatusAllowed(from, to), true, from + " -> " + to)
    }
  })

  it("every illegal pair is false (error)", () => {
    const legal = new Set(LEGAL.map(([a, b]) => a + ">" + b))
    for (const from of STATUSES) {
      for (const to of STATUSES) {
        if (from === to) {
          assert.equal(lib.nextStatusAllowed(from, to), false, from + " -> " + to)
          continue
        }
        const pair = from + ">" + to
        if (legal.has(pair)) continue
        assert.equal(lib.nextStatusAllowed(from, to), false, pair)
      }
    }
  })

  it("unknown status is false (error)", () => {
    assert.equal(lib.nextStatusAllowed("nope", "requested"), false)
    assert.equal(lib.nextStatusAllowed("review", "approved"), true)
    assert.equal(lib.nextStatusAllowed("generating", "approved"), true)
    assert.equal(lib.nextStatusAllowed("generating", "review"), true)
  })
})

describe("provenanceComplete", () => {
  it("full row is ok (expected)", () => {
    const result = lib.provenanceComplete(FULL_PROV)
    assert.equal(result.ok, true)
    assert.deepEqual(result.missing, [])
  })

  it("one field absent is named (error)", () => {
    for (const key of Object.keys(FULL_PROV)) {
      const row = { ...FULL_PROV }
      delete row[key]
      const result = lib.provenanceComplete(row)
      assert.equal(result.ok, false, key)
      assert.ok(result.missing.includes(key), key + " " + result.missing)
    }
  })

  it("seed 0 counts as present (edge)", () => {
    const result = lib.provenanceComplete({ ...FULL_PROV, seed: 0 })
    assert.equal(result.ok, true)
  })

  it("empty and null fields are named (error)", () => {
    assert.equal(lib.provenanceComplete({ ...FULL_PROV, prompt: "" }).ok, false)
    assert.equal(lib.provenanceComplete({ ...FULL_PROV, prompt: null }).ok, false)
    assert.ok(lib.provenanceComplete({ ...FULL_PROV, prompt: "" }).missing.includes("prompt"))
  })

  it("params_json is required (error)", () => {
    const row = { ...FULL_PROV }
    delete row.params_json
    const result = lib.provenanceComplete(row)
    assert.equal(result.ok, false)
    assert.ok(result.missing.includes("params_json"))
  })
})

describe("reproduceCheck", () => {
  it("matching hash is ok (expected)", () => {
    const resolved = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    const row = {
      ...HALIFAX_ROW,
      prompt: resolved.prompt,
      negative: resolved.negative,
      prompt_hash: lib.promptHash(resolved.prompt, resolved.negative),
      prompt_version: pack.prompt_version,
      style_version: pack.pack_version,
    }
    const result = lib.reproduceCheck(
      row,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(result.ok, true, JSON.stringify(result))
    assert.equal(result.expected, result.stored)
  })

  it("pack version move fails and reports both hashes (error)", () => {
    const resolved = lib.resolvePrompt(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    const stored = lib.promptHash(resolved.prompt, resolved.negative)
    const moved = {
      ...styleOf("journal-watercolour"),
      medium: "a different medium that moves the hash",
    }
    const result = lib.reproduceCheck(
      { ...HALIFAX_ROW, prompt_hash: stored },
      DAYS_SPEC,
      moved,
      HALIFAX_CONTEXT
    )
    assert.equal(result.ok, false)
    assert.notEqual(result.expected, result.stored)
    assert.equal(result.stored, stored)
    assert.equal(typeof result.expected, "string")
    assert.ok(result.expected.length === 64)
  })
})

describe("validateArtworkOf extras", () => {
  it("names an unknown collection", () => {
    const result = lib.validateArtworkOf(
      { ghosts: { roles: ["postcard"], facts: ["x"] } },
      {},
      pack
    )
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /ghosts/.test(i)))
  })

  it("null table is ok (boundary)", () => {
    const result = lib.validateArtworkOf(null, {}, pack)
    assert.equal(result.ok, true)
  })

  it("covers null spec, missing fields, and a null pack (error)", () => {
    const unknown = lib.validateArtworkOf({ ghosts: null }, {}, null)
    assert.equal(unknown.ok, false)
    assert.ok(unknown.issues.some((i) => /ghosts/.test(i)))
    const unscoped = lib.validateArtworkOf(
      { places: { roles: ["postcard"], facts: ["name"] } },
      { places: { hasScope: false, fields: ["name"] } },
      null
    )
    assert.equal(unscoped.ok, false)
    assert.ok(unscoped.issues.some((i) => /unscoped/.test(i)))
    const noFields = lib.validateArtworkOf(
      { days: { roles: ["postcard"], facts: ["place_name"] } },
      { days: { hasScope: true } },
      pack
    )
    assert.equal(noFields.ok, false)
    const emptyFacts = lib.validateArtworkOf(
      { days: { roles: ["postcard"] } },
      { days: { hasScope: true, fields: ["place_name"] } },
      pack
    )
    assert.equal(emptyFacts.ok, false)
  })
})
