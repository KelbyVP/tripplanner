/**
 * Prepare rows from the entry pack. The Qt model asserts the same vectors.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { validateAgainstSchema, loadPackSchema } from "../../tools/sync-pack-twin.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const display = require(join(root, "host/pb_hooks/entry/entry_display_lib.js"))
const pack = require(join(root, "host/pb_hooks/entry_rules_pack.js"))
const jsonPack = JSON.parse(readFileSync(join(root, "kit/data/entry_rules/packs/2026.09.1.json"), "utf8"))
const vectors = JSON.parse(readFileSync(join(root, "kit/data/entry_rules/vectors.json"), "utf8"))
const schema = loadPackSchema(join(root, "kit/data/entry_rules"))

describe("prepare display vectors", () => {
  for (const item of vectors.cases) {
    it(item.id + " matches the pack (expected)", () => {
      const rows = display.evaluatePrepare(jsonPack, item)
      assert.deepEqual(rows, item.rows)
      assert.deepEqual(display.evaluatePrepare(pack, item), item.rows)
    })
  }

  it("names country codes on every prepare regime (expected)", () => {
    const codes = { canada: ["CA"], schengen: ["PT", "ES"], gibraltar: ["GI"] }
    for (const regime of jsonPack.prepare_display.regimes) {
      assert.deepEqual(regime.country_codes, codes[regime.id], regime.id)
    }
  })

  it("refuses a pack with no prepare block (error)", () => {
    const broken = { ...jsonPack }
    delete broken.prepare_display
    assert.match(validateAgainstSchema(broken, schema).issues.join("|"), /prepare_display is missing/)
    assert.equal(validateAgainstSchema(jsonPack, schema).ok, true)
  })

  it("adds six months and clamps a short month (boundary)", () => {
    assert.equal(display.addMonths("2026-10-12", 6), "2027-04-12")
    assert.equal(display.addMonths("2026-08-31", 6), "2027-02-28")
    assert.equal(display.addMonths("", 6), "")
  })
})
