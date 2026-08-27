/**
 * Packing cover predicates: both sides of each boolean.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const covers = require(join(root, "host/pb_hooks/packing_covers.js"))

function item(over) {
  return {
    category: "jacket",
    roles: [],
    attributes: { layer: "outer", warmth: 3, formality: 3 },
    ...(over || {}),
    attributes: Object.assign(
      { layer: "outer", warmth: 3, formality: 3 },
      (over && over.attributes) || {}
    ),
  }
}

describe("packing_covers branches", () => {
  it("formalityCats falls back when the need is missing (boundary)", () => {
    assert.ok(Array.isArray(covers.formalityCats(0)))
    assert.ok(Array.isArray(covers.formalityCats(9)))
    assert.ok(covers.formalityCats(3).includes("jacket"))
    assert.ok(Array.isArray(covers.formalityCats(4)))
    assert.ok(Array.isArray(covers.formalityCats(-1)))
  })

  it("isShoe matches layer or category (expected)", () => {
    assert.equal(covers.isShoe(item({ attributes: { layer: "shoe" } })), true)
    assert.equal(covers.isShoe(item({ category: "shoe", attributes: { layer: "base" } })), true)
    assert.equal(covers.isShoe(item()), false)
  })

  it("coversFormality rejects a too-casual item (error)", () => {
    assert.equal(
      covers.coversFormality(item({ attributes: { formality: 1 } }), { need_formality: 3 }),
      false
    )
    assert.equal(
      covers.coversFormality(item({ category: "jacket", attributes: { formality: 3 } }), {
        need_formality: 3,
      }),
      true
    )
  })

  it("coversWarmth requires a mid/outer layer or jacket category (expected)", () => {
    assert.equal(covers.coversWarmth(item(), { need_warmth: 0 }), false)
    assert.equal(
      covers.coversWarmth(item({ attributes: { warmth: "x", layer: "outer" } }), { need_warmth: 2 }),
      false
    )
    assert.equal(
      covers.coversWarmth(item({ attributes: { warmth: 1, layer: "outer" } }), { need_warmth: 2 }),
      false
    )
    assert.equal(
      covers.coversWarmth(item({ attributes: { warmth: 3, layer: "mid" } }), { need_warmth: 2 }),
      true
    )
    assert.equal(
      covers.coversWarmth(
        item({ category: "jacket", attributes: { warmth: 3, layer: "base" } }),
        { need_warmth: 2 }
      ),
      true
    )
    assert.equal(
      covers.coversWarmth(
        item({ category: "shirt", attributes: { warmth: 3, layer: "base" } }),
        { need_warmth: 2 }
      ),
      false
    )
  })

  it("coversShell accepts waterproof or a rain-role shell (edge)", () => {
    assert.equal(covers.coversShell(item(), { need_shell: false }), false)
    assert.equal(
      covers.coversShell(item({ attributes: { waterproof: true } }), { need_shell: true }),
      true
    )
    assert.equal(
      covers.coversShell(
        item({ category: "jacket", roles: ["rain"], attributes: { waterproof: false } }),
        { need_shell: true }
      ),
      true
    )
    assert.equal(
      covers.coversShell(item({ category: "shirt", roles: [] }), { need_shell: true }),
      false
    )
    assert.equal(
      covers.coversShell(
        item({ category: "jacket", roles: ["other"], attributes: { waterproof: false } }),
        { need_shell: true }
      ),
      false
    )
    assert.equal(
      covers.coversShell(
        item({ category: "shirt", roles: ["rain"], attributes: { waterproof: false } }),
        { need_shell: true }
      ),
      false
    )
  })

  it("foot and climate helpers take the false path (boundary)", () => {
    assert.equal(covers.coversFootClosed(item(), { need_foot_closed: false }), false)
    assert.equal(
      covers.coversFootClosed(
        item({ category: "shoe", attributes: { layer: "shoe", shoe_type: "closed" } }),
        { need_foot_closed: true }
      ),
      true
    )
    assert.equal(
      covers.coversFootClosed(
        item({ category: "shoe", attributes: { layer: "shoe", shoe_type: "open" } }),
        { need_foot_closed: true }
      ),
      false
    )
    assert.equal(covers.coversFootWater(item(), { need_foot_water: false }), false)
    assert.equal(covers.coversFootWater(item(), { need_foot_water: true }), false)
    assert.equal(
      covers.coversFootWater(
        item({ category: "shoe", attributes: { layer: "shoe", wet_ok: true } }),
        { need_foot_water: true }
      ),
      true
    )
    assert.equal(covers.isClimateBase(item({ category: "underwear" })), false)
    assert.equal(covers.isClimateBase(item({ category: "sleep" })), false)
    assert.equal(
      covers.isClimateBase(item({ category: "shirt", attributes: { layer: "base" } })),
      true
    )
    assert.equal(covers.isClimateBase(item({ category: "base", attributes: { layer: "" } })), true)
    assert.equal(covers.isMidOuter(item({ attributes: { layer: "mid" } })), true)
    assert.equal(covers.isMidOuter(item({ category: "outer", attributes: { layer: "" } })), true)
    assert.equal(covers.isMidOuter(item({ category: "shirt", attributes: { layer: "base" } })), false)
    assert.equal(covers.isSwim(item({ category: "swim" })), true)
    assert.equal(covers.isSwim(item({ attributes: { layer: "swim" } })), true)
    assert.equal(covers.isSwim(item()), false)
    const layers = ["", "shoe", "mid", "outer", "layer", "jacket", "base", "swim"]
    const cats = ["", "shoe", "jacket", "layer", "outer", "shirt", "underwear", "sleep", "swim", "base", "accessory"]
    for (const layer of layers) {
      for (const cat of cats) {
        const it = {
          category: cat,
          roles: layer === "outer" ? ["rain"] : [],
          attributes: { layer, warmth: 3, formality: 3, waterproof: false, shoe_type: "closed", wet_ok: false },
        }
        covers.isShoe(it)
        covers.coversFormality(it, { need_formality: 1 })
        covers.coversWarmth(it, { need_warmth: 1 })
        covers.coversShell(it, { need_shell: true })
        covers.coversFootClosed(it, { need_foot_closed: true })
        covers.coversFootWater(it, { need_foot_water: true })
        covers.isClimateBase(it)
        covers.isMidOuter(it)
        covers.isSwim(it)
      }
    }
    assert.equal(
      covers.coversFormality(item({ category: "accessory", attributes: { formality: 3 } }), {
        need_formality: 3,
      }),
      false
    )
    assert.equal(
      covers.coversWarmth(item({ attributes: { warmth: 3, layer: "jacket" } }), { need_warmth: 1 }),
      true
    )
    assert.equal(
      covers.coversWarmth(item({ attributes: { warmth: 3, layer: "layer" } }), { need_warmth: 1 }),
      true
    )
    assert.equal(
      covers.coversWarmth(item({ category: "outer", attributes: { warmth: 3, layer: "" } }), {
        need_warmth: 1,
      }),
      true
    )
    assert.equal(
      covers.coversWarmth(item({ category: "layer", attributes: { warmth: 3, layer: "" } }), {
        need_warmth: 1,
      }),
      true
    )
    assert.equal(
      covers.coversFootWater(
        item({ category: "shoe", attributes: { layer: "shoe", shoe_type: "water" } }),
        { need_foot_water: true }
      ),
      true
    )
    assert.equal(covers.isMidOuter(item({ attributes: { layer: "outer" } })), true)
    assert.equal(covers.isMidOuter(item({ category: "layer", attributes: { layer: "" } })), true)
  })
})
