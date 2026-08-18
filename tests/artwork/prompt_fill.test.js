/**
 * Seam 3c — fillArtworkCreate and lease claim (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { DAYS_SPEC, HALIFAX_ROW, HALIFAX_CONTEXT } from "./halifax_fixture.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const lib = require(join(root, "pb/pb_hooks/pipeline/artwork.js"))
const pack = require(join(root, "pb/pb_hooks/artwork_style_pack.js"))

function styleOf(name) {
  return pack.styles[name]
}

describe("fillArtworkCreate", () => {
  it("stamps seed via seedFor when missing, then provenanceComplete passes", () => {
    const filled = lib.fillArtworkCreate(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    const expected = lib.seedFor(
      filled.subject_key,
      "postcard",
      filled.prompt_hash,
      1
    )
    assert.equal(filled.seed, expected)
    assert.equal(typeof filled.seed, "number")
    const check = lib.provenanceComplete({
      prompt: filled.prompt,
      prompt_hash: filled.prompt_hash,
      prompt_version: filled.prompt_version,
      style_version: filled.style_version,
      provider_id: "sdxl-comfyui",
      model_id: "ckpt",
      seed: filled.seed,
      params_json: '{"seed":1}',
      source_media: [],
      input_sha256: "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    })
    assert.equal(check.ok, true, check.missing && check.missing.join(", "))
    assert.equal(check.missing.includes("seed"), false)
  })

  it("stamps empty input pins so postcard approve needs no hand fill (expected)", () => {
    const filled = lib.fillArtworkCreate(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.deepEqual(filled.source_media, [])
    assert.equal(
      filled.input_sha256,
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
    )
    const check = lib.provenanceComplete({
      prompt: filled.prompt,
      prompt_hash: filled.prompt_hash,
      prompt_version: filled.prompt_version,
      style_version: filled.style_version,
      provider_id: "sdxl-comfyui",
      model_id: "ckpt",
      seed: filled.seed,
      params_json: '{"seed":1}',
      source_media: filled.source_media,
      input_sha256: filled.input_sha256,
    })
    assert.equal(check.ok, true, check.missing && check.missing.join(", "))
  })

  it("ignores a posted seed, versions, and attempt 0 (edge)", () => {
    const kept = lib.fillArtworkCreate(
      { ...HALIFAX_ROW, seed: 42, prompt_version: 99, style_version: "forged" },
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(kept.ok, true)
    const expected = lib.seedFor(
      kept.subject_key,
      "postcard",
      kept.prompt_hash,
      1
    )
    assert.equal(kept.seed, expected)
    assert.equal(kept.prompt_version, pack.prompt_version)
    assert.equal(kept.style_version, pack.pack_version)
    const zero = lib.fillArtworkCreate(
      { ...HALIFAX_ROW, attempt: 0 },
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(zero.ok, true)
    assert.equal(zero.attempt, 1)
    assert.equal(
      zero.seed,
      lib.seedFor(zero.subject_key, "postcard", zero.prompt_hash, 1)
    )
  })

  it("unknown role is refused by validateRequest (error)", () => {
    const filled = lib.fillArtworkCreate(
      { ...HALIFAX_ROW, role: "banner" },
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      {}
    )
    assert.equal(filled.ok, false)
    assert.ok(filled.errors.some((e) => /role/.test(e)))
  })

  it("ignores a posted subject_key and derives from facts (error)", () => {
    const filled = lib.fillArtworkCreate(
      { ...HALIFAX_ROW, subject_key: "forged:not-real" },
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.subject_key, "days:canada/halifax")
    assert.notEqual(filled.subject_key, "forged:not-real")
  })

  it("ignores posted status approved and stamps requested (error)", () => {
    const filled = lib.fillArtworkCreate(
      { ...HALIFAX_ROW, status: "approved" },
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      HALIFAX_CONTEXT
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.status, "requested")
  })

  it("passes packOverride into resolvePrompt (expected)", () => {
    const filled = lib.fillArtworkCreate(
      HALIFAX_ROW,
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      {},
      {
        ...pack,
        curated: { "days:canada/halifax": "from-pack-override" },
        negative: "neg-override",
      }
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.prompt, "from-pack-override")
    assert.equal(filled.negative, "neg-override")
    assert.equal(filled.prompt_source, "curated")
  })

  it("validateRequest uses packOverride roles (expected)", () => {
    const missing = lib.validateRequest(
      { ...HALIFAX_ROW, role: "postcard" },
      DAYS_SPEC,
      styleOf("journal-watercolour"),
      { ...pack, roles: {} }
    )
    assert.equal(missing.ok, false)
    assert.ok(missing.errors.some((e) => /recipe/.test(e)))
  })
})

describe("leaseClaimAllowed", () => {
  const now = new Date("2026-08-13T12:00:00Z")

  it("allows the matching token (expected)", () => {
    const result = lib.leaseClaimAllowed(
      {
        status: "generating",
        lease_token: "tok-a",
        lease_expires: "2026-08-13T13:00:00Z",
      },
      { status: "generating", lease_token: "tok-a" },
      now
    )
    assert.equal(result.ok, true)
  })

  it("rejects a different token while the lease is live (error)", () => {
    const result = lib.leaseClaimAllowed(
      {
        status: "generating",
        lease_token: "tok-a",
        lease_expires: "2026-08-13T13:00:00Z",
      },
      { status: "generating", lease_token: "tok-b" },
      now
    )
    assert.equal(result.ok, false)
    assert.match(result.error, /lease held/)
  })

  it("allows reclaim after expiry (edge)", () => {
    const result = lib.leaseClaimAllowed(
      {
        status: "generating",
        lease_token: "tok-a",
        lease_expires: "2026-08-13T11:00:00Z",
      },
      { status: "generating", lease_token: "tok-b" },
      now
    )
    assert.equal(result.ok, true)
  })

  it("allows missing existing, other statuses, and empty tokens (boundary)", () => {
    assert.equal(lib.leaseClaimAllowed(null, { status: "generating" }, now).ok, true)
    assert.equal(
      lib.leaseClaimAllowed(
        { status: "generating", lease_token: "a", lease_expires: "2026-08-13T13:00:00Z" },
        { status: "review", lease_token: "b" },
        now
      ).ok,
      true
    )
    assert.equal(
      lib.leaseClaimAllowed(
        { status: "requested", lease_token: "a", lease_expires: "2026-08-13T13:00:00Z" },
        { status: "generating", lease_token: "b" },
        now
      ).ok,
      true
    )
    assert.equal(
      lib.leaseClaimAllowed(
        { status: "generating", lease_token: "", lease_expires: "2026-08-13T13:00:00Z" },
        { status: "generating", lease_token: "b" },
        now
      ).ok,
      true
    )
    assert.equal(
      lib.leaseClaimAllowed(
        { status: "generating", lease_token: "a" },
        { status: "generating", lease_token: "b" },
        now
      ).ok,
      false
    )
    assert.equal(
      lib.leaseClaimAllowed(
        {
          status: "generating",
          lease_token: "a",
          lease_expires: new Date("2026-08-13T13:00:00Z"),
        },
        { status: "generating", lease_token: "b" },
        "2026-08-13T12:00:00Z"
      ).ok,
      false
    )
    assert.equal(
      lib.leaseClaimAllowed(
        { status: "generating", lease_token: "a", lease_expires: "2026-08-13T13:00:00Z" },
        null,
        now
      ).ok,
      true
    )
    assert.equal(
      lib.leaseClaimAllowed(
        { status: "generating", lease_token: "a", lease_expires: "not-a-date" },
        { status: "generating", lease_token: "b" }
      ).ok,
      false
    )
  })
})
