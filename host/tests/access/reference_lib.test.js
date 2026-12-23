/**
 * The T5 read route, pure half (contract 7.2, gap C11, step 1.17).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const reference = require(join(root, "host/pb_hooks/routes/reference_lib.js"))

describe("decideReferenceRequest", () => {
  it("accepts a subject the route can scope-check (expected)", () => {
    const asked = reference.decideReferenceRequest({
      subject_collection: "days",
      subject_id: "d1",
    })
    assert.deepEqual(asked, { collection: "days", id: "d1", errors: [] })
  })

  it("demands both halves (error)", () => {
    assert.deepEqual(reference.decideReferenceRequest({}).errors, [
      "reference: subject_collection is required",
      "reference: subject_id is required",
    ])
    assert.equal(reference.decideReferenceRequest(null).errors.length, 2)
  })

  it("refuses a collection with no scope to check against (error)", () => {
    // `facts` and `sources` carry no scope, so "is the caller a member" has no
    // answer for them, and a route that accepted one would answer with no check.
    const errors = reference.decideReferenceRequest({
      subject_collection: "facts",
      subject_id: "f1",
    }).errors
    assert.equal(errors.length, 1)
    assert.match(errors[0], /'facts' is not one of/)
    assert.deepEqual(reference.SUBJECT_COLLECTIONS, [
      "days",
      "occasions",
      "activities",
      "trips",
      "currency",
    ])
    assert.deepEqual(
      reference.decideReferenceRequest({
        subject_collection: "currency",
        subject_id: "USD",
      }),
      { collection: "currency", id: "USD", errors: [] }
    )
  })

  it("subjectRef is the one shape subject_ref takes (boundary)", () => {
    assert.equal(reference.subjectRef("days", "d1"), "days/d1")
  })
})

describe("projectFact", () => {
  const source = {
    name: "Port of Halifax",
    license: "cc_by",
    license_url: "https://example.test/by",
    attribution: "Port of Halifax",
  }

  it("carries the attribution a redistribution needs (expected)", () => {
    const row = reference.projectFact(
      { key: "tender", value: false, observed_on: "2026-01-01", confidence: 0.8 },
      source
    )
    assert.equal(row.key, "tender")
    assert.equal(row.value, false)
    assert.equal(row.confidence, 0.8)
    assert.equal(row.attribution, "Port of Halifax (https://example.test/by)")
    assert.equal(row.redistributable, true)
  })

  it("drops a fact whose source may not be stored (error)", () => {
    assert.equal(
      reference.projectFact({ key: "x" }, { name: "s", license: "proprietary" }),
      null
    )
  })

  it("answers for a fact with no source at all (edge)", () => {
    const row = reference.projectFact({ key: "x" }, null)
    assert.equal(row.source, "")
    assert.equal(row.attribution, "")
    assert.equal(row.redistributable, false)
    assert.equal(row.value, null)
    assert.equal(row.confidence, null)
    assert.deepEqual(reference.projectFact(null, null).key, "")
  })
})

describe("projectFacts", () => {
  const sources = {
    ok: { name: "OK", license: "public_domain" },
    bad: { name: "Bad", license: "unknown" },
  }

  it("orders by key, then observed_on, then source (expected)", () => {
    const out = reference.projectFacts(
      [
        { key: "b", source: ["ok"], observed_on: "2026-01-02" },
        { key: "a", source: ["ok"], observed_on: "2026-01-02" },
        { key: "a", source: ["ok"], observed_on: "2026-01-01" },
      ],
      sources
    )
    assert.deepEqual(
      out.map((f) => f.key + "/" + f.observed_on),
      ["a/2026-01-01", "a/2026-01-02", "b/2026-01-02"]
    )
  })

  it("lets the strictest source of a folded fact decide (expected)", () => {
    // facts.source is multi since 020 (S28). One source that refuses storage
    // refuses the whole fact - the fold cannot launder a licence.
    const out = reference.projectFacts([{ key: "k", source: ["ok", "bad"] }], sources)
    assert.deepEqual(out, [])
  })

  it("takes a single-valued source and an unresolved id (edge)", () => {
    assert.equal(reference.projectFacts([{ key: "k", source: "ok" }], sources).length, 1)
    assert.equal(
      reference.projectFacts([{ key: "k", source: ["gone"] }], sources)[0].source,
      ""
    )
  })

  it("takes junk in place of either argument (boundary)", () => {
    assert.deepEqual(reference.projectFacts(null, null), [])
    assert.deepEqual(reference.projectFacts("nope", "nope"), [])
    assert.equal(reference.projectFacts([null], sources).length, 1)
  })
})
