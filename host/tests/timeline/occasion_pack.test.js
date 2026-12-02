/**
 * S19: the timeline had no pack.
 *
 * `defaultOccasionsForDayKind` was a 140-line if-chain holding twelve occasion
 * templates. `drive` and `rest` are legal `days.kind` values and the chain fell
 * off the end for both, so a legal day kind produced no occasions and nothing
 * said so. Six subsystems were twinned packs; timeline was the one that was not.
 *
 * The templates are pack data now. This file holds the library to the pack, and
 * the pack to the vocabulary.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { validatePack } from "../../tools/sync-timeline.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const timeline = require(join(root, "host/pb_hooks/shared/timeline_lib.js"))
const vocab = require(join(root, "host/pb_hooks/vocabulary_pack.js"))
const pack = require(join(root, "host/pb_hooks/timeline_pack.js"))

describe("occasion templates come from the pack (S19)", () => {
  it("declares a row for every legal day kind (expected)", () => {
    assert.deepEqual(
      Object.keys(pack.occasion_templates).sort(),
      [...vocab.day_kinds].sort()
    )
  })

  it("gives every legal day kind at least one occasion (expected)", () => {
    for (const kind of vocab.day_kinds) {
      const drafts = timeline.defaultOccasionsForDayKind(kind)
      assert.ok(
        drafts.length > 0,
        kind + " is a legal days.kind and produced no occasions"
      )
    }
  })

  it("hands back a copy, so a caller cannot edit the pack (edge)", () => {
    const first = timeline.defaultOccasionsForDayKind("port")
    first[0].label = "mutated"
    const second = timeline.defaultOccasionsForDayKind("port")
    assert.notEqual(second[0].label, "mutated")
  })

  it("returns an empty list for a kind no column allows (error)", () => {
    assert.deepEqual(timeline.defaultOccasionsForDayKind("not_a_kind"), [])
    assert.deepEqual(timeline.defaultOccasionsForDayKind(""), [])
  })

  it("keeps every template valid against the vocabulary (expected)", () => {
    for (const kind of vocab.day_kinds) {
      for (const draft of timeline.defaultOccasionsForDayKind(kind)) {
        assert.equal(timeline.validateOccasion(draft).ok, true, draft.template_id)
      }
    }
  })

  it("shipped pack passes its own validator (expected)", () => {
    const result = validatePack(pack)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
  })
})

describe("evening dress is pack data too (S19)", () => {
  it("lifts the sea dinner and show rows (expected)", () => {
    const day = { date: "2026-09-30", kind: "sea" }
    const out = timeline.materializeOccasionsForDay(day, {
      eveningDates: ["2026-09-30"],
    })
    const lifted = out.filter((d) => d.dress_code === pack.evening_dress.dress_code)
    assert.equal(lifted.length, pack.evening_dress.kinds.length)
  })
})

describe("two days on one date still sort deterministically (C46)", () => {
  it("breaks the date tie on id, not on caller order (boundary)", () => {
    const days = [
      { id: "d2", date: "2026-09-29", kind: "port" },
      { id: "d1", date: "2026-09-29", kind: "port" },
    ]
    const byId = timeline.buildTripTimeline(days, [], []).map((r) => r.day.id)
    assert.deepEqual(byId, ["d1", "d2"])
    const reversed = timeline
      .buildTripTimeline([days[1], days[0]], [], [])
      .map((r) => r.day.id)
    assert.deepEqual(reversed, ["d1", "d2"])
  })
})
