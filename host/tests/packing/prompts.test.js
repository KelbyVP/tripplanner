/**
 * Brief 07 PR1c — pack task prompts. pack_scope_id required; no Scope A fallback.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { toyInput } from "./toy_fixture.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const packing = require(join(root, "host/pb_hooks/packing/packing_lib.js"))

const plans = packing.recommendPacking(toyInput()).plans

describe("summarizeForPackTask", () => {
  it("returns detail, counts, and stays at or under 1000 chars", () => {
    const sum = packing.summarizeForPackTask(plans, {
      engine_version: "2026.08.1",
      climate_pack_version: "2026.08.1",
    })
    assert.ok(sum.line_count >= 1)
    assert.equal(typeof sum.gap_count, "number")
    assert.ok(sum.detail.length <= 1000)
    assert.match(sum.detail, /Pack/)
  })

  it("accepts a missing plans list", () => {
    const sum = packing.summarizeForPackTask(null, {})
    assert.equal(sum.line_count, 0)
    assert.equal(sum.gap_count, 0)
  })

  it("tolerates null plan rows and missing line arrays", () => {
    const sum = packing.summarizeForPackTask([
      null,
      { traveler_id: "", lines: null, gaps: null },
    ])
    assert.equal(sum.line_count, 0)
    assert.match(sum.detail, /traveler/)
  })

  it("uses stats.gap_count and traveler fallback, then truncates long detail", () => {
    const fat = []
    for (let i = 0; i < 80; i++) {
      fat.push({
        traveler: "very-long-traveler-name-" + i,
        lines: [{ name: "x" }],
        gaps: [],
        stats: { gap_count: 2 },
      })
    }
    const sum = packing.summarizeForPackTask(fat, {})
    assert.equal(sum.gap_count, 160)
    assert.ok(sum.detail.length <= 1000)
  })

  it("buildPackSuitcasePrompt uses a default detail when summary is empty", () => {
    const out = packing.buildPackSuitcasePrompt(
      { start: "2026-09-26" },
      {},
      { pack_scope_id: "scope-B" }
    )
    assert.equal(out.length, 1)
    assert.match(out[0].detail, /Pack suitcase/)
  })

  it("treats a missing summary as the suitcase default and truncates a long detail", () => {
    const missing = packing.buildPackSuitcasePrompt(
      { start: "2026-09-26" },
      null,
      { pack_scope_id: "scope-B" }
    )
    assert.equal(missing.length, 1)
    assert.equal(missing[0].detail, "Pack suitcase.")
    assert.equal(missing[0].concern_key, "trip:t:pack_suitcase")
    const long = "x".repeat(1200)
    const trimmed = packing.buildPackSuitcasePrompt(
      { id: "escape1", start: "2026-09-26" },
      { detail: long },
      { pack_scope_id: "scope-B" }
    )
    assert.equal(trimmed[0].detail.length, 1000)
    assert.ok(trimmed[0].detail.endsWith("..."))
    assert.deepEqual(
      packing.buildPackSuitcasePrompt(null, { detail: "x" }, { pack_scope_id: "scope-B" }),
      []
    )
  })
})

describe("buildPackSuitcasePrompt", () => {
  it("requires pack_scope_id and does not fall back to trip scope", () => {
    const sum = packing.summarizeForPackTask(plans, {})
    const trip = {
      id: "escape1",
      start: "2026-09-26",
      scope: "scope-A",
      name: "Escape",
    }
    assert.deepEqual(packing.buildPackSuitcasePrompt(trip, sum, {}), [])
    assert.deepEqual(
      packing.buildPackSuitcasePrompt(trip, sum, { pack_scope_id: "" }),
      []
    )
    const out = packing.buildPackSuitcasePrompt(trip, sum, {
      pack_scope_id: "scope-B",
    })
    assert.equal(out.length, 1)
    assert.equal(out[0].scope_id, "scope-B")
    assert.equal(out[0].concern_key, "trip:escape1:pack_suitcase")
    assert.equal(out[0].title, "Pack suitcase")
    assert.equal(out[0].module, "wardrobe")
    assert.equal(out[0].source, "trip")
    assert.equal(out[0].remediation_days, 7)
    assert.equal(out[0].buffer_days, 3)
    assert.ok(out[0].detail.length <= 1000)
    assert.equal(out[0].detail.includes("neckline"), false)
  })

  it("returns empty when trip start is missing", () => {
    const sum = packing.summarizeForPackTask(plans, {})
    assert.deepEqual(
      packing.buildPackSuitcasePrompt({ id: "t" }, sum, {
        pack_scope_id: "scope-B",
      }),
      []
    )
  })
})

describe("buildPackingGapsPrompt", () => {
  it("omits the prompt when gap_count is 0", () => {
    const trip = { id: "escape1", start: "2026-09-26" }
    const out = packing.buildPackingGapsPrompt(trip, plans, {
      pack_scope_id: "scope-B",
    })
    assert.deepEqual(out, [])
  })

  it("emits packing_gaps when gaps exist and pack_scope_id is set", () => {
    const gappy = packing.recommendPacking(
      toyInput({ items: [] })
    ).plans
    const trip = { id: "escape1", start: "2026-09-26" }
    assert.deepEqual(packing.buildPackingGapsPrompt(trip, gappy, {}), [])
    const out = packing.buildPackingGapsPrompt(trip, gappy, {
      pack_scope_id: "scope-B",
    })
    assert.equal(out.length, 1)
    assert.equal(out[0].concern_key, "trip:escape1:packing_gaps")
    assert.equal(out[0].scope_id, "scope-B")
    assert.ok(out[0].detail.length <= 1000)
  })
})
