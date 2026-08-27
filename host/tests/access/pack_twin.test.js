/**
 * Shared makeTwin factory + packing hash-key lock.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { makeTwin } from "../../tools/sync-pack-twin.mjs"
import {
  contentHash as packingHash,
  comparePacks as packingCompare,
} from "../../tools/sync-packing-climate.mjs"
import {
  contentHash as entryHash,
  comparePacks as entryCompare,
  defaultPaths as entryPaths,
  loadJsonPack,
  loadJsPack,
  writeJsTwin,
  stableStringify,
} from "../../tools/sync-entry-pack.mjs"

describe("makeTwin", () => {
  it("re-exports the functions wrapper tests already import (expected)", () => {
    assert.equal(typeof entryHash, "function")
    assert.equal(typeof entryCompare, "function")
    assert.equal(typeof entryPaths, "function")
    assert.equal(typeof loadJsonPack, "function")
    assert.equal(typeof loadJsPack, "function")
    assert.equal(typeof writeJsTwin, "function")
    assert.equal(typeof stableStringify, "function")
    const twin = makeTwin({
      hashKeys: ["observed_on"],
      header: { brief: "t", dataRel: "d/", tool: "t" },
      banner: "t",
      paths() {
        return { jsonPath: "j", jsPath: "s" }
      },
    })
    assert.equal(typeof twin.contentHash, "function")
    assert.equal(typeof twin.comparePacks, "function")
    assert.equal(typeof twin.run, "function")
  })
})

describe("packing HASH_KEYS", () => {
  it("omits pack_version so a version-only change is one compare issue (expected)", () => {
    const a = {
      pack_version: "2026.08.1",
      observed_on: "2026-08-13",
      disclaimer: "x",
      default_band: "mild",
      by_date: {},
      by_kind: {},
    }
    const b = { ...a, pack_version: "2026.08.2" }
    assert.equal(packingHash(a), packingHash(b))
    const result = packingCompare(a, b)
    assert.equal(result.ok, false)
    assert.equal(result.issues.length, 1)
    assert.match(result.issues[0], /pack_version/)
  })
})
