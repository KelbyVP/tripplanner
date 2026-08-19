/**
 * Presence table for days.segment_time_offset_min. No PocketBase.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

const TOKEN = "days.segment_time_offset_min is required"

let lib

before(() => {
  lib = require(join(hooksDir, "days_offset_lib.js"))
})

describe("assertOffsetPresent create", () => {
  it("refuses a missing key (expected)", () => {
    const result = lib.assertOffsetPresent({ trip: "t1" }, { create: true })
    assert.equal(result.ok, false)
    assert.equal(result.error, TOKEN)
  })

  it("accepts an explicit 0 (expected)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: 0 },
      { create: true }
    )
    assert.equal(result.ok, true)
    assert.equal(result.value, 0)
  })

  it("accepts a negative integer (expected)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: -240 },
      { create: true }
    )
    assert.equal(result.ok, true)
    assert.equal(result.value, -240)
  })

  it("refuses null (error)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: null },
      { create: true }
    )
    assert.equal(result.ok, false)
    assert.equal(result.error, TOKEN)
  })

  it("refuses an empty string (error)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: "" },
      { create: true }
    )
    assert.equal(result.ok, false)
    assert.equal(result.error, TOKEN)
  })

  it("refuses a non-number string (error)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: "east" },
      { create: true }
    )
    assert.equal(result.ok, false)
    assert.equal(result.error, TOKEN)
  })

  it("refuses NaN and Infinity (error)", () => {
    assert.equal(
      lib.assertOffsetPresent({ segment_time_offset_min: NaN }, { create: true }).ok,
      false
    )
    assert.equal(
      lib.assertOffsetPresent({ segment_time_offset_min: Infinity }, { create: true })
        .ok,
      false
    )
  })
})

describe("assertOffsetPresent update", () => {
  it("keeps a stored value when the key is omitted (expected)", () => {
    const result = lib.assertOffsetPresent({ place_name: "Halifax" }, { create: false })
    assert.equal(result.ok, true)
    assert.equal(result.error, undefined)
  })

  it("accepts an explicit 0 (expected)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: 0 },
      { create: false }
    )
    assert.equal(result.ok, true)
    assert.equal(result.value, 0)
  })

  it("accepts a negative integer (expected)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: -240 },
      { create: false }
    )
    assert.equal(result.ok, true)
    assert.equal(result.value, -240)
  })

  it("refuses null (error)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: null },
      { create: false }
    )
    assert.equal(result.ok, false)
    assert.equal(result.error, TOKEN)
  })

  it("refuses an empty string (error)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: "" },
      { create: false }
    )
    assert.equal(result.ok, false)
    assert.equal(result.error, TOKEN)
  })

  it("refuses a non-number string (error)", () => {
    const result = lib.assertOffsetPresent(
      { segment_time_offset_min: "east" },
      { create: false }
    )
    assert.equal(result.ok, false)
    assert.equal(result.error, TOKEN)
  })
})

describe("assertOffsetPresent body edge", () => {
  it("skips a missing body (edge)", () => {
    assert.deepEqual(lib.assertOffsetPresent(null, { create: true }), {
      ok: true,
      skipped: true,
    })
    assert.deepEqual(lib.assertOffsetPresent(undefined, { create: true }), {
      ok: true,
      skipped: true,
    })
  })

  it("skips a non-object body (edge)", () => {
    assert.equal(lib.assertOffsetPresent("x", { create: true }).skipped, true)
    assert.equal(lib.assertOffsetPresent(1, { create: true }).skipped, true)
  })

  it("treats a missing opts as update (edge)", () => {
    const result = lib.assertOffsetPresent({ place_name: "Halifax" })
    assert.equal(result.ok, true)
  })
})
