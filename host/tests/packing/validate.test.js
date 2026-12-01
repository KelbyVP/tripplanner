/**
 * Brief 07 PR1c — validatePlanDraft and assertNoPrivateLeak (dedicated file).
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

describe("validatePlanDraft", () => {
  it("accepts a complete toy plan", () => {
    const plan = packing.recommendPacking(toyInput()).plans[0]
    const r = packing.validatePlanDraft(plan)
    assert.equal(r.ok, true)
    assert.equal(r.errors.length, 0)
  })

  it("rejects empty covers on include lines", () => {
    const r = packing.validatePlanDraft({
      lines: [{ name: "Orphan", decision: "include", covers_occasion_ids: [] }],
    })
    assert.equal(r.ok, false)
  })

  it("fail-closed helper throws when an include line has empty covers", () => {
    assert.throws(
      () =>
        packing.validatePlanDraft(
          {
            lines: [
              { name: "Orphan", decision: "include", covers_occasion_ids: [] },
            ],
          },
          { throwIfInvalid: true }
        ),
      /include line missing covers_occasion_ids: Orphan/
    )
  })
})

describe("validatePlanDraft why-coverage (Brief 17 K14)", () => {
  const covered = {
    decision: "include",
    name: "Navy blazer",
    covers_occasion_ids: ["occ1"],
    reason: "Navy blazer — formality 3.",
  }

  it("accepts a plan whose every include, leave-out, and gap has a reason", () => {
    const r = packing.validatePlanDraft({
      lines: [covered],
      leave_out: [{ item_id: "x", name: "Parka", reason: "Too warm for this sailing." }],
      gaps: [{ id: "g1", kind: "formality", reason: "No black-tie jacket." }],
    })
    assert.equal(r.ok, true)
    assert.equal(r.errors.length, 0)
  })

  it("rejects an include line with an empty reason", () => {
    const r = packing.validatePlanDraft({
      lines: [{ ...covered, reason: "" }],
    })
    assert.equal(r.ok, false)
    assert.equal(r.errors.length, 1)
    assert.match(r.errors[0], /include line missing reason: Navy blazer/)
  })

  it("rejects an include line with a whitespace-only reason", () => {
    const r = packing.validatePlanDraft({
      lines: [{ ...covered, reason: "   " }],
    })
    assert.equal(r.ok, false)
    assert.ok(r.errors.some((e) => /include line missing reason/.test(e)))
  })

  it("rejects a leave-out entry with an empty reason", () => {
    const r = packing.validatePlanDraft({
      lines: [covered],
      leave_out: [{ name: "Parka", reason: "" }],
    })
    assert.equal(r.ok, false)
    assert.ok(r.errors.some((e) => /leave-out missing reason: Parka/.test(e)))
  })

  it("rejects a gap with an empty reason", () => {
    const r = packing.validatePlanDraft({
      lines: [covered],
      gaps: [{ id: "g1", reason: "" }],
    })
    assert.equal(r.ok, false)
    assert.ok(r.errors.some((e) => /gap missing reason/.test(e)))
  })

  it("reports one error per offender", () => {
    const r = packing.validatePlanDraft({
      lines: [{ ...covered, reason: "" }],
      leave_out: [{ name: "Parka", reason: "" }],
    })
    assert.equal(r.ok, false)
    assert.equal(r.errors.length, 2)
  })

  it("throwIfInvalid names the include line when its reason is empty", () => {
    assert.throws(
      () =>
        packing.validatePlanDraft(
          { lines: [{ ...covered, reason: "" }] },
          { throwIfInvalid: true }
        ),
      /include line missing reason: Navy blazer/
    )
  })

  it("skips an excluded line with an empty reason", () => {
    const r = packing.validatePlanDraft({
      lines: [
        { decision: "exclude", name: "Ski pants", reason: "", covers_occasion_ids: [] },
        covered,
      ],
    })
    assert.equal(r.ok, true)
  })

  it("accepts empty lines with no reason claim", () => {
    const r = packing.validatePlanDraft({ lines: [] })
    assert.equal(r.ok, true)
    assert.equal(r.errors.length, 0)
  })
})

describe("assertNoPrivateLeak", () => {
  it("allows a clean plan and throws on nested neckline", () => {
    packing.assertNoPrivateLeak({ lines: [{ name: "Ok" }], notes: "" })
    assert.throws(
      () =>
        packing.assertNoPrivateLeak({
          gaps: [{ reason: "x", neckline_depth: 2 }],
        }),
      /neckline/i
    )
  })
})

describe("validatePlanDraft extra branches", () => {
  it("skips non-include decisions and records a private leak as an error", () => {
    const skip = packing.validatePlanDraft({
      lines: [{ decision: "skip", covers_occasion_ids: [] }],
    })
    assert.equal(skip.ok, true)
    const leak = packing.validatePlanDraft({
      lines: [
        {
          decision: "include",
          name: "X",
          covers_occasion_ids: ["a"],
          neckline: 1,
        },
      ],
    })
    assert.equal(leak.ok, false)
    assert.ok(leak.errors.some((e) => /neckline/i.test(e)))
  })

  it("validatePlanDraft handles missing plan and a nameless line", () => {
    const a = packing.validatePlanDraft()
    assert.equal(a.ok, true)
    const b = packing.validatePlanDraft({
      lines: [null, { decision: "include", covers_occasion_ids: [] }],
    })
    assert.equal(b.ok, false)
  })

  it("mapOccasionKeysToIds accepts missing lines and gaps", () => {
    const out = packing.mapOccasionKeysToIds({}, { k: "id1" })
    assert.ok(out)
  })

  it("mapOccasionKeysToIds drops duplicate mapped ids", () => {
    const out = packing.mapOccasionKeysToIds(
      {
        lines: [{ covers_occasion_ids: ["k1", "k2"] }],
        gaps: [{ closes_occasion_ids: ["k1", "k1"] }],
      },
      { k1: "id1", k2: "id1" }
    )
    assert.deepEqual(out.lines[0].covers_occasion_ids, ["id1"])
    assert.deepEqual(out.gaps[0].closes_occasion_ids, ["id1"])
  })

  it("mapOccasionKeysToIds accepts a missing map as empty", () => {
    assert.throws(
      () =>
        packing.mapOccasionKeysToIds(
          { lines: [{ covers_occasion_ids: ["k"] }], gaps: [] },
          null
        ),
      /unknown occasion/
    )
  })
})

describe("assertPackingPlanRefsExist", () => {
  const hooksDir = join(root, "host/pb_hooks")
  class BadRequestError extends Error {
    constructor(msg) {
      super(msg)
      this.value = msg
      this.name = "BadRequestError"
    }
  }

  function recordOf(fields) {
    return { get: (name) => fields[name] }
  }

  function callAssert(fields, app) {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const checks = require(join(hooksDir, "shared/after_write_lib.js"))
    checks.assertPackingPlanRefsExist(app, recordOf(fields))
  }

  function appWith(ids) {
    return {
      findRecordById(collection, id) {
        if (ids[collection] === id) return { get: () => id }
        throw new Error("missing")
      },
    }
  }

  it("accepts a trip and traveler that exist (expected)", () => {
    assert.doesNotThrow(() =>
      callAssert(
        { trip: "t1", traveler: "u1" },
        appWith({ trips: "t1", travelers: "u1" })
      )
    )
  })

  it("rejects a missing trip (error)", () => {
    assert.throws(
      () => callAssert({ trip: "", traveler: "u1" }, appWith({})),
      (err) => /trip is required/.test(String(err && err.message))
    )
  })

  it("rejects a trip that does not exist (error)", () => {
    assert.throws(
      () =>
        callAssert(
          { trip: "gone", traveler: "u1" },
          appWith({ travelers: "u1" })
        ),
      (err) => /trip not found/.test(String(err && err.message))
    )
  })

  it("rejects a missing traveler (error)", () => {
    assert.throws(
      () =>
        callAssert({ trip: "t1", traveler: "" }, appWith({ trips: "t1" })),
      (err) => /traveler is required/.test(String(err && err.message))
    )
  })

  it("rejects a traveler that does not exist (error)", () => {
    assert.throws(
      () =>
        callAssert(
          { trip: "t1", traveler: "gone" },
          appWith({ trips: "t1" })
        ),
      (err) => /traveler not found/.test(String(err && err.message))
    )
  })
})

describe("validatePlanDraft names a row that has no name of its own", () => {
  // Six short-circuits in this file were never taken by any test, and the gate
  // could not see it: node's branch column kept whichever shape of the function
  // it read first (defect D-20), and the coarse shape had no inner ranges to
  // miss. Under the deterministic merge the file read 88.00 against a 94 floor.
  it("reads a hole in leave_out as an empty entry, reported by index", () => {
    const r = packing.validatePlanDraft({ leave_out: [null] })
    assert.equal(r.ok, false)
    assert.deepEqual(r.errors, ["leave-out missing reason: 0"])
  })

  it("names a leave-out row by its name when it has one", () => {
    const r = packing.validatePlanDraft({ leave_out: [{ name: "Parka" }] })
    assert.deepEqual(r.errors, ["leave-out missing reason: Parka"])
  })

  it("reads a hole in gaps as an empty entry, reported by index", () => {
    const r = packing.validatePlanDraft({ gaps: [null] })
    assert.equal(r.ok, false)
    assert.deepEqual(r.errors, ["gap missing reason: 0"])
  })

  it("falls back from a gap's id to its kind, and then to the index", () => {
    assert.deepEqual(
      packing.validatePlanDraft({ gaps: [{ id: "g1", kind: "formal" }] }).errors,
      ["gap missing reason: g1"],
    )
    assert.deepEqual(
      packing.validatePlanDraft({ gaps: [{ kind: "formal" }] }).errors,
      ["gap missing reason: formal"],
    )
    assert.deepEqual(
      packing.validatePlanDraft({ gaps: [{}] }).errors,
      ["gap missing reason: 0"],
    )
  })
})

describe("ncl prohibited stub", () => {
  const ncl = require(join(root, "host/pb_hooks/packing_ncl_stub.js"))

  it("returns no warnings for a missing list or a clear name", () => {
    assert.deepEqual(ncl.nclProhibitedWarnings(null), [])
    assert.deepEqual(ncl.nclProhibitedWarnings([{ name: "navy polo" }]), [])
    assert.deepEqual(ncl.nclProhibitedWarnings([{}]), [])
  })

  it("warns once when a name contains a prohibited token", () => {
    assert.deepEqual(ncl.nclProhibitedWarnings([{ name: "Folding Drone" }]), [
      "ncl_prohibited:Folding Drone",
    ])
  })
})
