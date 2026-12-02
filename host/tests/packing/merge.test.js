/**
 * Brief 07 PR1c — mergePackingPlan (K10 cash-identical).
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

const built = packing.recommendPacking(toyInput()).plans[0]

describe("mergePackingPlan", () => {
  it("forcePack rebuilds and clears user_edited", () => {
    const existing = Object.assign({}, built, {
      user_edited: true,
      notes: "keep me",
      lines: [{ name: "hand line", covers_occasion_ids: ["x"] }],
    })
    const out = packing.mergePackingPlan(existing, built, { forcePack: true })
    assert.equal(out.user_edited, false)
    assert.deepEqual(out.lines, built.lines)
  })

  it("preserves the entire body when user_edited is true", () => {
    const existing = {
      trip_id: "old-trip",
      scope_id: "old-scope",
      traveler_id: "old-trav",
      status: "active",
      user_edited: true,
      engine_version: "old",
      climate_pack_version: "old-cli",
      prefs: { laundry: true, color_base: "red" },
      lines: [{ name: "hand", covers_occasion_ids: ["k"] }],
      leave_out: [{ name: "left" }],
      gaps: [{ kind: "formality" }],
      stats: { gap_count: 9 },
      notes: "human note",
    }
    const out = packing.mergePackingPlan(existing, built, {})
    assert.equal(out.user_edited, true)
    assert.deepEqual(out.lines, existing.lines)
    assert.deepEqual(out.leave_out, existing.leave_out)
    assert.deepEqual(out.gaps, existing.gaps)
    assert.deepEqual(out.prefs, existing.prefs)
    assert.equal(out.notes, "human note")
    assert.equal(out.status, "active")
    assert.equal(out.engine_version, "old")
  })

  it("A7: missing engine_version falls back to the built plan", () => {
    const existing = {
      user_edited: true,
      lines: [{ name: "hand", covers_occasion_ids: ["k"] }],
      leave_out: [],
      gaps: [],
      prefs: {},
      stats: {},
    }
    const out = packing.mergePackingPlan(existing, built, {})
    assert.equal(out.engine_version, built.engine_version)
    assert.equal(out.climate_pack_version, built.climate_pack_version)
    assert.equal(out.status, "draft")
    assert.equal(out.trip_id, built.trip_id)
    assert.equal(out.notes, "")
  })

  it("A7: missing prefs/lines/leave_out/gaps/stats fall back to empty", () => {
    const out = packing.mergePackingPlan({ user_edited: true }, built, {})
    assert.deepEqual(out.prefs, {})
    assert.deepEqual(out.lines, [])
    assert.deepEqual(out.leave_out, [])
    assert.deepEqual(out.gaps, [])
    assert.deepEqual(out.stats, {})
  })

  it("rebuilds when user_edited is not set", () => {
    const existing = Object.assign({}, built, { notes: "stale" })
    const out = packing.mergePackingPlan(existing, built)
    assert.equal(out.user_edited, false)
    assert.deepEqual(out.lines, built.lines)
  })

  it("fresh merge when existing is missing", () => {
    const out = packing.mergePackingPlan(null, built, {})
    assert.equal(out.user_edited, false)
    assert.deepEqual(out.lines, built.lines)
  })

  it("keeps stored trip/scope/traveler when user_edited", () => {
    const out = packing.mergePackingPlan(
      {
        user_edited: true,
        trip_id: "t1",
        scope_id: "s1",
        traveler_id: "tr1",
        engine_version: "e1",
        climate_pack_version: "c1",
        lines: [],
        notes: "n",
      },
      built,
      {}
    )
    assert.equal(out.trip_id, "t1")
    assert.equal(out.scope_id, "s1")
    assert.equal(out.traveler_id, "tr1")
    assert.equal(out.engine_version, "e1")
    assert.equal(out.climate_pack_version, "c1")
  })
})
