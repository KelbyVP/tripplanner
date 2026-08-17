/**
 * Remaining packing_covers branch alternatives.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const covers = require(join(root, "pb/pb_hooks/packing_covers.js"))

describe("packing_covers layer and category alternatives", () => {
  const need = {
    need_formality: 2,
    need_warmth: 2,
    need_shell: true,
    need_foot_closed: true,
    need_foot_water: true,
  }

  it("covers warmth via every accepted layer and category (expected)", () => {
    assert.equal(
      covers.coversWarmth({ category: "shirt", attributes: { warmth: 3, layer: "layer" } }, need),
      true
    )
    assert.equal(
      covers.coversWarmth({ category: "shirt", attributes: { warmth: 3, layer: "jacket" } }, need),
      true
    )
    assert.equal(
      covers.coversWarmth({ category: "outer", attributes: { warmth: 3, layer: "base" } }, need),
      true
    )
    assert.equal(
      covers.isMidOuter({ category: "outer", attributes: {} }),
      true
    )
    assert.equal(
      covers.isMidOuter({ category: "shirt", attributes: { layer: "outer" } }),
      true
    )
    assert.equal(covers.formalityCats(-1).length > 0, true)
    assert.equal(
      covers.coversFootWater(
        { category: "shoe", attributes: { layer: "shoe", shoe_type: "water" } },
        need
      ),
      true
    )
  })
})
