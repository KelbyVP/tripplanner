/**
 * Pure source license helpers. No PocketBase.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

let lib

before(() => {
  lib = require(join(hooksDir, "license_lib.js"))
})

describe("mayStore", () => {
  it("returns true when may_store_raw is true (expected)", () => {
    assert.equal(lib.mayStore({ may_store_raw: true }), true)
  })

  it("returns false when may_store_raw is false (expected)", () => {
    assert.equal(lib.mayStore({ may_store_raw: false }), false)
  })

  it("returns false when the source or bool is missing (error)", () => {
    assert.equal(lib.mayStore({}), false)
    assert.equal(lib.mayStore(null), false)
    assert.equal(lib.mayStore(undefined), false)
    assert.equal(lib.mayStore("x"), false)
  })
})

describe("mayRedistribute", () => {
  it("returns true when may_redistribute is true (expected)", () => {
    assert.equal(lib.mayRedistribute({ may_redistribute: true }), true)
  })

  it("returns false when may_redistribute is false (expected)", () => {
    assert.equal(lib.mayRedistribute({ may_redistribute: false }), false)
  })

  it("returns false when the bool is missing (error)", () => {
    assert.equal(lib.mayRedistribute({}), false)
    assert.equal(lib.mayRedistribute(null), false)
  })
})

describe("attributionFor", () => {
  it("trims a stored line (expected)", () => {
    assert.equal(lib.attributionFor({ attribution: "  NCL  " }), "NCL")
  })

  it("returns empty when the line is empty or missing (edge)", () => {
    assert.equal(lib.attributionFor({ attribution: "" }), "")
    assert.equal(lib.attributionFor({}), "")
    assert.equal(lib.attributionFor(null), "")
  })
})

describe("requiresAttribution", () => {
  it("requires a line for CC-BY-SA (expected)", () => {
    assert.equal(lib.requiresAttribution({ license: "CC-BY-SA-4.0" }), true)
  })

  it("does not require a line for CC0 (expected)", () => {
    assert.equal(lib.requiresAttribution({ license: "CC0-1.0" }), false)
    assert.equal(lib.requiresAttribution({ license: "CC0" }), false)
  })

  it("requires a line for an unknown license (error)", () => {
    assert.equal(lib.requiresAttribution({ license: "NCL-terms" }), true)
    assert.equal(lib.requiresAttribution({ license: "proprietary" }), true)
  })

  it("requires a line when the license is empty or missing (error)", () => {
    assert.equal(lib.requiresAttribution({ license: "" }), true)
    assert.equal(lib.requiresAttribution({}), true)
    assert.equal(lib.requiresAttribution(null), true)
    assert.equal(lib.requiresAttribution({ license: "  " }), true)
  })
})
