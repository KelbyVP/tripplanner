/**
 * The three AFTER_WRITE delegates Phase 1 adds (steps 1.9, 1.18, 1.20).
 *
 * Each is a thin body over a pure lib, and each has to be DRIVEN from a node
 * test to be measured: moving code into a lib measures nothing until something
 * requires it, which is why `lifecycle_libs.test.js` exists for the step 2.3
 * bodies and why this file exists for these.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

// The two PocketBase JSVM globals after_write_lib runs under.
globalThis.__hooks = hooksDir.split("\\").join("/")
if (typeof globalThis.BadRequestError !== "function") {
  globalThis.BadRequestError = class BadRequestError extends Error {
    constructor(message) {
      super(message)
      this.name = "BadRequestError"
    }
  }
}

const checks = require(join(hooksDir, "after_write_lib.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const dispatch = require(join(hooksDir, "dispatch/after_write.js"))

/** A record stand-in: reads a bag, records what the check writes back. */
function recordOf(values) {
  const data = { ...values }
  return {
    data,
    get: (name) => data[name],
    set: (name, value) => {
      data[name] = value
    },
  }
}

describe("assertConflictParticipants (step 1.9, gap C42)", () => {
  it("is the registered check and the same function object (expected)", () => {
    assert.equal(catalog.AFTER_WRITE.conflicts, "assertConflictParticipants")
    assert.equal(
      dispatch.resolveAfterWriteCheck("assertConflictParticipants"),
      checks.assertConflictParticipants
    )
  })

  it("derives participants from versions[].by (expected)", () => {
    const record = recordOf({
      versions: [{ by: "u1" }, { by: "u2" }, { by: "u1" }],
    })
    checks.assertConflictParticipants({}, record)
    assert.deepEqual(record.data.participants, ["u1", "u2"])
    assert.deepEqual(record.data.contested_fields, [])
  })

  it("keeps the fields a row already contests (edge)", () => {
    const record = recordOf({
      versions: [{ by: "u1", field: "port_name" }],
      contested_fields: ["port_name"],
    })
    checks.assertConflictParticipants({}, record)
    assert.deepEqual(record.data.contested_fields, ["port_name"])
  })

  it("refuses a row the T6 rule would hide from everyone (error)", () => {
    // No author means an empty `participants`, and the T6 rule reads that
    // field: the row would be invisible to the very people contesting it.
    assert.throws(
      () => checks.assertConflictParticipants({}, recordOf({ versions: [] })),
      /names no author/
    )
    assert.throws(
      () => checks.assertConflictParticipants({}, recordOf({ versions: { by: "u1" } })),
      /must be a list/
    )
  })
})

describe("assertSourceLicense (step 1.18, gap C28)", () => {
  it("is the registered check and the same function object (expected)", () => {
    assert.equal(catalog.AFTER_WRITE.sources, "assertSourceLicense")
    assert.equal(
      dispatch.resolveAfterWriteCheck("assertSourceLicense"),
      checks.assertSourceLicense
    )
  })

  it("passes a declared licence (expected)", () => {
    assert.doesNotThrow(() =>
      checks.assertSourceLicense(
        {},
        recordOf({ license: "official_terms", attribution: "NCL" })
      )
    )
  })

  it("refuses a blank licence and an undeclared one (error)", () => {
    assert.throws(
      () => checks.assertSourceLicense({}, recordOf({})),
      /must be declared/
    )
    assert.throws(
      () => checks.assertSourceLicense({}, recordOf({ license: "wtfpl" })),
      /is not one of/
    )
  })

  it("joins several complaints into one message (edge)", () => {
    assert.throws(
      () => checks.assertSourceLicense({}, recordOf({ license: "cc_by_sa" })),
      /requires an attribution line; .*requires license_url/
    )
  })
})

describe("assertPackingItemStates (step 1.20, gap S12)", () => {
  it("is registered beside the refs check, as a list (expected)", () => {
    assert.deepEqual(catalog.AFTER_WRITE.packing_plans, [
      "assertPackingPlanRefsExist",
      "assertPackingItemStates",
    ])
    assert.equal(
      dispatch.resolveAfterWriteCheck("assertPackingItemStates"),
      checks.assertPackingItemStates
    )
  })

  it("passes a plan with legal states and one with none (expected)", () => {
    assert.doesNotThrow(() =>
      checks.assertPackingItemStates({}, recordOf({ item_states: { i1: "packed" } }))
    )
    assert.doesNotThrow(() => checks.assertPackingItemStates({}, recordOf({})))
  })

  it("refuses a state the vocabulary does not hold (error)", () => {
    assert.throws(
      () =>
        checks.assertPackingItemStates(
          {},
          recordOf({ item_states: { i1: "left_home" } })
        ),
      /not one of owned, to_buy, packed, worn/
    )
  })

  it("reads pack_lib, not packing_helpers (boundary)", () => {
    // packing_helpers pulls the whole recommender chain in behind it, and a
    // boot-time check has no business loading a packing engine to check four
    // strings. The require line is the assertion.
    const body = String(checks.assertPackingItemStates)
      .split(String.fromCharCode(10))
      .filter((line) => !line.trim().startsWith("//"))
      .join(" ")
    assert.match(body, /require\(`\$\{__hooks\}\/pack_lib\.js`\)/)
    assert.equal(/require\([^)]*packing_helpers/.test(body), false)
  })
})
