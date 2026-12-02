/**
 * Brief 07 PR1a — formality map, attribute adapter, category defaults.
 * Expected, edge, and error cases.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const packing = require(join(root, "host/pb_hooks/packing/packing_lib.js"))
const helpers = require(join(root, "host/pb_hooks/packing_helpers.js"))
const covers = require(join(root, "host/pb_hooks/packing_covers.js"))
const stages = require(join(root, "host/pb_hooks/packing/packing_stages.js"))

describe("formalityOfDressCode (K8)", () => {
  it("maps the four production dress codes", () => {
    assert.equal(packing.formalityOfDressCode("casual"), 1)
    assert.equal(packing.formalityOfDressCode("active / sportswear"), 1)
    assert.equal(packing.formalityOfDressCode("smart casual"), 2)
    assert.equal(packing.formalityOfDressCode("evening"), 3)
  })

  it("maps aliases active and sportswear", () => {
    assert.equal(packing.formalityOfDressCode("active"), 1)
    assert.equal(packing.formalityOfDressCode("sportswear"), 1)
  })

  it("trims and lowercases", () => {
    assert.equal(packing.formalityOfDressCode("  Evening "), 3)
  })

  it("unknown dress code returns 2 (synthetic; production never hits this)", () => {
    assert.equal(packing.formalityOfDressCode("black tie optional"), 2)
    assert.equal(packing.formalityOfDressCode(""), 2)
    assert.equal(packing.formalityOfDressCode(null), 2)
  })

  it("never emits 0 or 4 from dress codes", () => {
    const samples = [
      "casual",
      "active / sportswear",
      "smart casual",
      "evening",
      "unknown",
      "",
    ]
    for (const s of samples) {
      const v = packing.formalityOfDressCode(s)
      assert.ok(v !== 0 && v !== 4, String(s) + " -> " + v)
    }
  })

  it("FORMALITY_MAP keys match the locked table", () => {
    assert.equal(packing.FORMALITY_MAP.casual, 1)
    assert.equal(packing.FORMALITY_MAP["active / sportswear"], 1)
    assert.equal(packing.FORMALITY_MAP["smart casual"], 2)
    assert.equal(packing.FORMALITY_MAP.evening, 3)
  })
})

describe("legacy adapter and formalityOfItem", () => {
  it("legacy { formal: true } becomes formality 3", () => {
    const item = {
      category: "jacket",
      attributes: { color: "navy", formal: true },
    }
    assert.equal(packing.formalityOfItem(item), 3)
    const norm = packing.normalizeItemAttributes(item)
    assert.equal(norm.attributes.formality, 3)
    assert.equal(norm.attributes.color_family, "navy")
    assert.ok(norm.warnings.length >= 1)
    assert.ok(item.attributes.formality == null, "must not mutate input")
  })

  it("legacy { formal: false } becomes formality 1", () => {
    const item = { category: "top", attributes: { formal: false } }
    assert.equal(packing.formalityOfItem(item), 1)
  })

  it("canonical formality wins over legacy formal", () => {
    const item = {
      category: "shirt",
      attributes: { formality: 2, formal: true },
    }
    assert.equal(packing.formalityOfItem(item), 2)
  })

  it("category default applies when formality still missing", () => {
    assert.equal(packing.formalityOfItem({ category: "jacket", attributes: {} }), 3)
    assert.equal(packing.formalityOfItem({ category: "underwear", attributes: {} }), 0)
    assert.equal(packing.formalityOfItem({ category: "sleep", attributes: {} }), 0)
  })
})

describe("validateItemAttributes", () => {
  it("legacy-only keys warn and stay ok when category is set", () => {
    const r = packing.validateItemAttributes({
      category: "shirt",
      attributes: { color: "blue", formal: true },
    })
    assert.equal(r.ok, true)
    assert.ok(r.warnings.length >= 1)
  })

  it("missing category is not ok", () => {
    const r = packing.validateItemAttributes({ attributes: { formality: 2 } })
    assert.equal(r.ok, false)
    assert.ok(r.errors.length >= 1)
  })

  it("empty category is not ok", () => {
    const r = packing.validateItemAttributes({ category: "  ", attributes: {} })
    assert.equal(r.ok, false)
  })

  it("canonical attributes are ok with no legacy warning", () => {
    const r = packing.validateItemAttributes({
      category: "jacket",
      attributes: {
        color_family: "navy",
        formality: 3,
        layer: "outer",
        warmth: 3,
      },
    })
    assert.equal(r.ok, true)
    assert.equal(r.warnings.length, 0)
  })
})

describe("CATEGORY_DEFAULTS", () => {
  it("has locked rows for jacket, underwear, sleep", () => {
    assert.deepEqual(packing.CATEGORY_DEFAULTS.jacket, {
      formality: 3,
      layer: "outer",
      warmth: 3,
    })
    assert.deepEqual(packing.CATEGORY_DEFAULTS.underwear, {
      formality: 0,
      layer: "base",
      warmth: 0,
    })
    assert.deepEqual(packing.CATEGORY_DEFAULTS.sleep, {
      formality: 0,
      layer: "base",
      warmth: 1,
    })
  })
})

describe("asId helper", () => {
  it("accepts string, object, and empty", () => {
    assert.equal(packing.asId("abc"), "abc")
    assert.equal(packing.asId({ id: "xyz" }), "xyz")
    assert.equal(packing.asId(null), "")
    assert.equal(packing.asId(undefined), "")
    assert.equal(packing.asId({}), "")
    assert.equal(packing.asId(0), "0")
    assert.equal(packing.asId(false), "false")
  })
})

describe("formalityOfItem non-finite", () => {
  it("returns 1 when formality is not a number after normalize", () => {
    const item = {
      category: "unknown-cat",
      attributes: { formality: "nope" },
    }
    assert.equal(packing.formalityOfItem(item), 1)
  })

  it("normalize and validate tolerate a missing item", () => {
    const n = packing.normalizeItemAttributes(null)
    assert.ok(n.attributes)
    const v = packing.validateItemAttributes(null)
    assert.equal(v.ok, false)
  })

  it("validate warns when legacy keys mix with a partial canonical set", () => {
    const r = packing.validateItemAttributes({
      category: "shirt",
      attributes: { formality: 2, color: "navy" },
    })
    assert.equal(r.ok, true)
    assert.ok(r.warnings.length >= 1)
  })

  it("applies category default layer and warmth when they are missing", () => {
    const n = packing.normalizeItemAttributes({
      category: "shirt",
      attributes: { formality: 2 },
    })
    assert.equal(n.attributes.layer, "base")
    assert.equal(n.attributes.warmth, 1)
    const mixed = packing.validateItemAttributes({
      category: "shirt",
      attributes: { formality: 2, color_family: "navy", formal: true, color: "navy" },
    })
    assert.equal(mixed.ok, true)
    const noAttrs = packing.normalizeItemAttributes({
      category: "jacket",
      attributes: "nope",
    })
    assert.equal(noAttrs.attributes.layer, "outer")
    assert.equal(noAttrs.attributes.warmth, 3)
  })

  it("coversWarmth accepts jacket/layer/outer by category when layer is not mid", () => {
    const occ = { need_warmth: 2 }
    assert.equal(
      helpers.coversWarmth(
        { category: "jacket", attributes: { layer: "base", warmth: 3 }, roles: [] },
        occ
      ),
      true
    )
    assert.equal(
      helpers.coversWarmth(
        { category: "layer", attributes: { layer: "base", warmth: 3 }, roles: [] },
        occ
      ),
      true
    )
    assert.equal(
      helpers.coversWarmth(
        { category: "outer", attributes: { layer: "base", warmth: 3 }, roles: [] },
        occ
      ),
      true
    )
    assert.equal(
      helpers.coversWarmth(
        { category: "shirt", attributes: { layer: "base", warmth: 3 }, roles: [] },
        occ
      ),
      false
    )
    assert.equal(packing.coversWarmth, undefined)
  })

  it("asId accepts a numeric id on an object", () => {
    assert.equal(packing.asId({ id: 99 }), "99")
  })
})

describe("occasionNaturalKey", () => {
  it("is stable for a fixed occ+day", () => {
    const day = { date: "2026-10-04T00:00:00.000Z" }
    const occ = {
      kind: "dinner",
      start: "18:30",
      label: "Dinner onboard",
    }
    assert.equal(
      packing.occasionNaturalKey(occ, day),
      "2026-10-04|dinner|18:30|Dinner onboard"
    )
    assert.equal(
      packing.occasionNaturalKey(occ, day),
      packing.occasionNaturalKey(occ, day)
    )
  })

  it("keeps four segments when fields are empty", () => {
    assert.equal(packing.occasionNaturalKey({}, {}), "|||")
    assert.equal(packing.occasionNaturalKey(null, null), "|||")
  })
})

describe("cover predicates and suggestedForFacet", () => {
  const occ = {
    need_formality: 3,
    need_warmth: 2,
    need_shell: true,
    need_foot_closed: true,
    need_foot_water: true,
    covered: {
      formality: false,
      warmth: false,
      shell: false,
      foot_closed: false,
      foot_water: false,
    },
  }
  const jacket = {
    category: "jacket",
    attributes: { warmth: 3, layer: "outer", waterproof: true, shoe_type: "closed" },
    roles: ["rain"],
  }
  const shoe = {
    category: "shoe",
    attributes: { layer: "shoe", shoe_type: "water", wet_ok: true, warmth: 0 },
    roles: [],
  }
  const mid = {
    category: "layer",
    attributes: { layer: "mid", warmth: 2 },
    roles: [],
  }

  it("suggestedForFacet and formalityCats cover every kind", () => {
    assert.equal(stages.suggestedForFacet("formality", { need_formality: 3 }), "jacket")
    assert.equal(stages.suggestedForFacet("warmth", {}), "jacket")
    assert.equal(stages.suggestedForFacet("shell", {}), "outer")
    assert.equal(stages.suggestedForFacet("foot_closed", {}), "shoe")
    assert.equal(stages.suggestedForFacet("foot_water", {}), "shoe")
    assert.equal(stages.suggestedForFacet("swim", {}), "swim")
    assert.equal(stages.suggestedForFacet("layer_span", {}), "shirt")
    assert.equal(stages.suggestedForFacet("other-kind", {}), "other")
    assert.ok(helpers.formalityCats(0).indexOf("shirt") >= 0)
    assert.ok(helpers.formalityCats(4).indexOf("jacket") >= 0)
    assert.ok(helpers.formalityCats(99).indexOf("shirt") >= 0)
    assert.equal(packing.formalityCats, undefined)
    assert.equal(helpers.isClimateBase({ category: "underwear", attributes: { layer: "base" } }), false)
    assert.equal(helpers.isClimateBase({ category: "shirt", attributes: { layer: "base" } }), true)
    assert.equal(helpers.isSwim({ category: "swim", attributes: {} }), true)
    assert.equal(
      helpers.coversShell(
        { category: "outer", attributes: { waterproof: true }, roles: [] },
        { need_shell: true }
      ),
      true
    )
    assert.equal(
      helpers.coversShell(
        { category: "outer", attributes: {}, roles: ["rain"] },
        { need_shell: true }
      ),
      true
    )
    assert.equal(
      helpers.coversShell(
        { category: "shirt", attributes: {}, roles: [] },
        { need_shell: true }
      ),
      false
    )
    assert.equal(covers.isShoe({ category: "shoe", attributes: {} }), true)
    assert.equal(covers.isShoe({ category: "shirt", attributes: { layer: "shoe" } }), true)
    assert.equal(
      helpers.coversFormality(
        { category: "sock", attributes: { formality: 0 } },
        { need_formality: 3 }
      ),
      false
    )
    assert.equal(
      helpers.coversFootClosed(
        { category: "shoe", attributes: { shoe_type: "closed" } },
        { need_foot_closed: true }
      ),
      true
    )
    assert.equal(
      helpers.coversFootClosed(
        { category: "shirt", attributes: {} },
        { need_foot_closed: true }
      ),
      false
    )
    assert.equal(
      helpers.coversFootWater(
        { category: "shoe", attributes: { wet_ok: true } },
        { need_foot_water: true }
      ),
      true
    )
    assert.equal(
      helpers.coversFootWater(
        { category: "shirt", attributes: {} },
        { need_foot_water: true }
      ),
      false
    )
    assert.equal(helpers.isMidOuter({ category: "jacket", attributes: {} }), true)
    assert.equal(helpers.isMidOuter({ category: "shirt", attributes: { layer: "mid" } }), true)
    assert.equal(helpers.isClimateBase({ category: "base", attributes: {} }), true)
    assert.equal(helpers.isClimateBase({ category: "sleep", attributes: { layer: "base" } }), false)
    assert.equal(helpers.isSwim({ category: "shirt", attributes: { layer: "swim" } }), true)
  })

  it("cover predicates refuse when the facet is not demanded", () => {
    const quiet = {
      need_formality: 3,
      need_warmth: 0,
      need_shell: false,
      need_foot_closed: false,
      need_foot_water: false,
    }
    assert.equal(helpers.coversWarmth(jacket, quiet), false)
    assert.equal(helpers.coversShell(jacket, quiet), false)
    assert.equal(helpers.coversFootClosed(shoe, quiet), false)
    assert.equal(helpers.coversFootWater(shoe, quiet), false)
    assert.equal(helpers.coversFormality(jacket, { need_formality: 3 }), true)
    assert.equal(helpers.coversFormality(mid, { need_formality: 3 }), false)
    assert.equal(helpers.coversWarmth(mid, occ), true)
    const cold = {
      category: "shirt",
      attributes: { layer: "base", warmth: 1 },
      roles: [],
    }
    assert.equal(helpers.coversWarmth(cold, occ), false)
    const layerLayer = {
      category: "other",
      attributes: { layer: "layer", warmth: 3 },
      roles: [],
    }
    const jacketLayer = {
      category: "other",
      attributes: { layer: "jacket", warmth: 3 },
      roles: [],
    }
    assert.equal(helpers.coversWarmth(layerLayer, occ), true)
    assert.equal(helpers.coversWarmth(jacketLayer, occ), true)
    const shoeLayer = {
      category: "other",
      attributes: { layer: "shoe", shoe_type: "closed" },
      roles: [],
    }
    assert.equal(helpers.coversFootClosed(shoeLayer, occ), true)
    const notShoe = {
      category: "shirt",
      attributes: { layer: "base", shoe_type: "water", wet_ok: true },
      roles: [],
    }
    assert.equal(helpers.coversFootWater(notShoe, occ), false)
    assert.equal(helpers.coversFootClosed(notShoe, occ), false)
  })
})

describe("isWarmItemOnHotTrip", () => {
  it("flags a warm item when the trip high clears the pack threshold (expected)", () => {
    assert.equal(stages.isWarmItemOnHotTrip({ attributes: { warmth: 5 } }, 24), true)
  })

  it("stays quiet one step under either threshold (boundary)", () => {
    assert.equal(stages.isWarmItemOnHotTrip({ attributes: { warmth: 5 } }, 23), false)
    assert.equal(stages.isWarmItemOnHotTrip({ attributes: { warmth: 4 } }, 24), false)
  })

  it("stays quiet when the item has no warmth (edge)", () => {
    assert.equal(stages.isWarmItemOnHotTrip({ attributes: {} }, 40), false)
  })
})
