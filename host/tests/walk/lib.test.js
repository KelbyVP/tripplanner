/**
 * Seam: walk_lib pure functions.
 *
 * The library the walk descriptor names as its promptModule. Pure: no database,
 * no clock, no network, no randomness. It hashes through hash_lib.js and keys
 * through ident_lib.js rather than holding a third copy of either - both prompt
 * libraries used to carry byte-identical sha256 helpers, and that is the class
 * of drift this whole engine exists to remove.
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
const hooksDir = join(root, "host/pb_hooks")

const walk = require(join(hooksDir, "assets/walk_lib.js"))
const pack = require(join(hooksDir, "walk_method_pack.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const artwork = require(join(hooksDir, "assets/artwork_prompt_lib.js"))

const SPEC = catalog.WALK_OF.days
const METHOD = pack.methods[SPEC.method]

function halifaxRow(over) {
  return {
    subject_collection: "days",
    subject_id: "day4",
    role: "ashore",
    place_name: "Halifax",
    country: "Canada",
    kind: "port",
    date: "2026-09-29",
    ...(over || {}),
  }
}

describe("subject key and context", () => {
  it("keys a day exactly as the artwork side keys the same day (expected)", () => {
    const row = halifaxRow()
    assert.equal(walk.subjectKey("days", row, SPEC), "days:canada/halifax")
    assert.equal(
      walk.subjectKey("days", row, SPEC),
      artwork.subjectKey("days", row, catalog.ARTWORK_OF.days)
    )
  })

  it("the context is the place and the date, nothing derived (expected)", () => {
    const ctx = walk.contextFromSubject(halifaxRow(), SPEC)
    assert.deepEqual(ctx, { port: "Halifax", country: "Canada", date: "2026-09-29" })
    assert.deepEqual(walk.contextFromSubject(null, SPEC), { port: "", country: "", date: "" })
    assert.deepEqual(walk.contextFromSubject({}, null), { port: "", country: "", date: "" })
  })

  it("renders the pack question with the place in it (expected)", () => {
    const prompt = walk.renderQuestion(METHOD, walk.contextFromSubject(halifaxRow(), SPEC))
    assert.match(prompt, /Halifax/)
    assert.match(prompt, /Canada/)
    assert.doesNotMatch(prompt, /\{port\}/)
    assert.doesNotMatch(prompt, /\{country\}/)
    for (const line of METHOD.assumptions) assert.ok(prompt.includes(line), line)
  })

  it("an absent method or context renders nothing rather than a half prompt (error)", () => {
    assert.equal(walk.renderQuestion(null, { port: "Halifax", country: "Canada" }), "")
    assert.equal(walk.renderQuestion({}, { port: "Halifax" }), "")
    assert.equal(walk.renderQuestion(METHOD, null), "")
    assert.equal(walk.renderQuestion(METHOD, { port: "", country: "Canada" }), "")
    assert.equal(walk.renderQuestion(METHOD, { port: "Halifax", country: "" }), "")
    assert.equal(
      walk.renderQuestion({ question: "{port} in {country}" }, { port: "A", country: "B" }),
      "A in B"
    )
  })

  it("the prompt hash moves with the prompt and with the method version (edge)", () => {
    const a = walk.promptHash("walk from the pier", "2026.08.1")
    const b = walk.promptHash("walk from the pier", "2026.08.2")
    const c = walk.promptHash("walk from the quay", "2026.08.1")
    assert.equal(a.length, 64)
    assert.notEqual(a, b)
    assert.notEqual(a, c)
    assert.equal(a, walk.promptHash("walk from the pier", "2026.08.1"))
  })
})

describe("fillWalkCreate", () => {
  it("fills the row the engine stamps (expected)", () => {
    const row = halifaxRow()
    const filled = walk.fillWalkCreate(row, SPEC, METHOD, walk.contextFromSubject(row, SPEC))
    assert.equal(filled.ok, true, (filled.errors || []).join(", "))
    assert.deepEqual(filled.errors, [])
    assert.equal(filled.subject_key, "days:canada/halifax")
    assert.equal(filled.place_name, "Halifax")
    assert.equal(filled.country, "Canada")
    assert.equal(filled.status, "requested")
    assert.equal(filled.prompt_source, "derived")
    assert.equal(filled.prompt_hash.length, 64)
    assert.equal(filled.prompt_version, pack.prompt_version)
    assert.equal(filled.method_version, pack.pack_version)
    assert.equal(filled.attempt, 1)
    assert.equal(typeof filled.seed, "number")
    assert.match(filled.prompt, /Halifax/)
  })

  it("the seed is a function of the key, role, hash and attempt (edge)", () => {
    const row = halifaxRow()
    const ctx = walk.contextFromSubject(row, SPEC)
    const first = walk.fillWalkCreate(row, SPEC, METHOD, ctx)
    const again = walk.fillWalkCreate(halifaxRow(), SPEC, METHOD, ctx)
    assert.equal(first.seed, again.seed)
    const retry = walk.fillWalkCreate(halifaxRow({ attempt: 2 }), SPEC, METHOD, ctx)
    assert.equal(retry.attempt, 2)
    assert.notEqual(retry.seed, first.seed)
    const elsewhere = walk.fillWalkCreate(
      halifaxRow({ place_name: "Sydney NS" }),
      SPEC,
      METHOD,
      walk.contextFromSubject(halifaxRow({ place_name: "Sydney NS" }), SPEC)
    )
    assert.notEqual(elsewhere.seed, first.seed)
  })

  it("names every reason it cannot fill, one at a time (error)", () => {
    const ctx = walk.contextFromSubject(halifaxRow(), SPEC)
    const nullRow = walk.fillWalkCreate(null, SPEC, METHOD, ctx)
    assert.equal(nullRow.ok, false)
    assert.deepEqual(nullRow.errors, ["row is null or undefined"])
    const cases = [
      [{ subject_collection: "" }, /subject_collection is empty/],
      [{ subject_id: "" }, /subject_id is empty/],
      [{ role: "postcard" }, /role is not in spec.roles/],
      [{ place_name: "" }, /place_name is empty/],
      [{ country: "" }, /country is empty/],
    ]
    for (const [over, pattern] of cases) {
      const out = walk.fillWalkCreate(halifaxRow(over), SPEC, METHOD, ctx)
      assert.equal(out.ok, false, JSON.stringify(over))
      assert.ok(out.errors.some((e) => pattern.test(e)), out.errors.join(", "))
    }
    const noMethod = walk.fillWalkCreate(halifaxRow(), SPEC, null, ctx)
    assert.equal(noMethod.ok, false)
    assert.ok(noMethod.errors.some((e) => /method/.test(e)), noMethod.errors.join(", "))
  })

  it("an empty resolved prompt is refused rather than stamped (boundary)", () => {
    const bare = walk.fillWalkCreate(
      halifaxRow(),
      SPEC,
      { rounding: "ceil" },
      walk.contextFromSubject(halifaxRow(), SPEC)
    )
    assert.equal(bare.ok, false)
    assert.ok(bare.errors.some((e) => /prompt/.test(e)), bare.errors.join(", "))
    const noSpec = walk.fillWalkCreate(halifaxRow(), null, METHOD, null)
    assert.equal(noSpec.ok, false)
  })
})

describe("minutesPresent", () => {
  function row(over) {
    return {
      walk_min: 18,
      taxi_min: 8,
      basis: "Follows the waterfront boardwalk to Lower Water Street.",
      ...(over || {}),
    }
  }

  it("whole non-negative minutes inside the bounds, with a basis (expected)", () => {
    const out = walk.minutesPresent(row(), METHOD)
    assert.equal(out.ok, true, out.errors.join(", "))
    assert.deepEqual(out.errors, [])
  })

  it("the bounds are inclusive at both ends (edge)", () => {
    assert.equal(walk.minutesPresent(row({ walk_min: 0 }), METHOD).ok, true)
    assert.equal(walk.minutesPresent(row({ walk_min: 120 }), METHOD).ok, true)
    assert.equal(walk.minutesPresent(row({ taxi_min: 0 }), METHOD).ok, true)
    assert.equal(walk.minutesPresent(row({ taxi_min: 60 }), METHOD).ok, true)
    const over = walk.minutesPresent(row({ walk_min: 121 }), METHOD)
    assert.equal(over.ok, false)
    assert.ok(over.errors.some((e) => /walk_min is above 120/.test(e)), over.errors.join(", "))
    const taxiOver = walk.minutesPresent(row({ taxi_min: 61 }), METHOD)
    assert.equal(taxiOver.ok, false)
    assert.ok(taxiOver.errors.some((e) => /taxi_min is above 60/.test(e)))
  })

  it("fractional, negative, null, and a numeric string each fail on their own reason (error)", () => {
    // LeaveByWalkPack::duration already applies this rule client-side
    // (features/leave-by/LeaveByWalkPack.cpp:24-35): absent, non-numeric,
    // fractional and negative all answer -1, and none of them is rounded into a
    // zero-minute walk. The server must not accept what the client refuses.
    const fractional = walk.minutesPresent(row({ walk_min: 18.5 }), METHOD)
    assert.equal(fractional.ok, false)
    assert.ok(
      fractional.errors.some((e) => /walk_min is not a whole number of minutes/.test(e)),
      fractional.errors.join(", ")
    )
    const negative = walk.minutesPresent(row({ walk_min: -1 }), METHOD)
    assert.equal(negative.ok, false)
    assert.ok(negative.errors.some((e) => /walk_min is below 0/.test(e)), negative.errors.join(", "))
    const missing = walk.minutesPresent(row({ walk_min: null }), METHOD)
    assert.equal(missing.ok, false)
    assert.ok(missing.errors.some((e) => /walk_min is missing/.test(e)), missing.errors.join(", "))
    const text = walk.minutesPresent(row({ walk_min: "18" }), METHOD)
    assert.equal(text.ok, false)
    assert.ok(text.errors.some((e) => /walk_min is not a number/.test(e)), text.errors.join(", "))
    const emptyBasis = walk.minutesPresent(row({ basis: "" }), METHOD)
    assert.equal(emptyBasis.ok, false)
    assert.ok(emptyBasis.errors.some((e) => /basis is empty/.test(e)), emptyBasis.errors.join(", "))
    const shortBasis = walk.minutesPresent(row({ basis: "pier walk" }), METHOD)
    assert.equal(shortBasis.ok, false)
    assert.ok(
      shortBasis.errors.some((e) => /basis is shorter than 12 characters/.test(e)),
      shortBasis.errors.join(", ")
    )
  })

  it("a null row or a method with no bounds is refused, not defaulted (boundary)", () => {
    const nullRow = walk.minutesPresent(null, METHOD)
    assert.equal(nullRow.ok, false)
    assert.deepEqual(nullRow.errors, ["row is null or undefined"])
    const noMethod = walk.minutesPresent(row(), null)
    assert.equal(noMethod.ok, false)
    assert.ok(noMethod.errors.some((e) => /method/.test(e)), noMethod.errors.join(", "))
    const noBounds = walk.minutesPresent(row(), { rounding: "ceil" })
    assert.equal(noBounds.ok, false)
    // No basis_min_chars on the method means one character is enough, never zero.
    const noMin = walk.minutesPresent(row({ basis: "x" }), {
      bounds: METHOD.bounds,
    })
    assert.equal(noMin.ok, true, noMin.errors.join(", "))
  })
})

describe("provenanceComplete", () => {
  function provenanced(over) {
    return {
      prompt: "How many minutes from the berth at Halifax?",
      prompt_hash: "a".repeat(64),
      prompt_version: 1,
      method_version: "2026.08.1",
      provider_id: "fake",
      model_id: "fake-walk",
      seed: 12345,
      params_json: "{}",
      ...(over || {}),
    }
  }

  it("a fully provenanced row is complete (expected)", () => {
    const out = walk.provenanceComplete(provenanced())
    assert.equal(out.ok, true, (out.missing || []).join(", "))
    assert.deepEqual(out.missing, [])
    assert.deepEqual(walk.PROVENANCE_FIELDS, [
      "prompt",
      "prompt_hash",
      "prompt_version",
      "method_version",
      "provider_id",
      "model_id",
      "seed",
      "params_json",
    ])
  })

  it("every provenance field, blanked one at a time, is named (error)", () => {
    for (const name of walk.PROVENANCE_FIELDS) {
      const out = walk.provenanceComplete(provenanced({ [name]: "" }))
      assert.equal(out.ok, false, name + " blank still read as complete")
      assert.deepEqual(out.missing, [name])
    }
  })

  it("a zero seed is a seed, and a null row is missing everything (boundary)", () => {
    assert.equal(walk.provenanceComplete(provenanced({ seed: 0 })).ok, true)
    const none = walk.provenanceComplete(null)
    assert.equal(none.ok, false)
    assert.deepEqual(none.missing, walk.PROVENANCE_FIELDS)
  })
})

describe("walk_lib holds no third copy of a shared primitive", () => {
  it("hashes through hash_lib and keys through ident_lib (expected)", () => {
    const source = readFileSync(join(hooksDir, "assets/walk_lib.js"), "utf8")
    assert.match(source, /require\("\.\.\/shared\/ident_lib\.js"\)/)
    assert.doesNotMatch(source, /function stableStringify/)
    assert.doesNotMatch(source, /function sha256/)
    assert.doesNotMatch(source, /createHash/)
    assert.doesNotMatch(source, /function slugPart/)
    assert.doesNotMatch(source, /function seedFor/)
    // walk_lib takes no catalog, the way caption_lib does not: the engine hands
    // it the spec, so there is nothing for it to look one up in.
    assert.doesNotMatch(source, /catalog\.js/)
  })

  it("artwork_prompt_lib answers from the same shared module (expected)", () => {
    const ident = require(join(hooksDir, "shared/ident_lib.js"))
    assert.equal(artwork.subjectKey, ident.subjectKey)
    assert.equal(artwork.slugPart, ident.slugPart)
    assert.equal(artwork.seedFor, ident.seedFor)
    assert.equal(artwork.normalizeAttempt, ident.normalizeAttempt)
    assert.equal(artwork.getUniqueID, ident.getUniqueID)
    assert.equal(walk.subjectKey, ident.subjectKey)
  })
})
