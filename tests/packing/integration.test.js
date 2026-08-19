/**
 * Brief 07 PR3 — packing seed seam.
 * Expected: fresh seed writes 2 plans.
 * Edge: re-seed is a no-op; user_edited survives without force.
 * Error: unknown occasion key fails closed; duplicate grain stops.
 *
 * Uses a stamp fixture so it does not collide with isolation.test.js.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { PASSWORD, ITEM_DEFS } from "../fixtures/reference-trip-data.js"
import {
  hasPb,
  authAdmin,
  createUser,
  createScope,
  createTrip,
  createDay,
  makeStamp,
} from "../support/harness.js"
import {
  buildEscapeDayDrafts,
  buildEscapeOccasionDrafts,
} from "../../tools/escape-timeline-drafts.mjs"
import {
  itemBodies,
  recommendMappedPlans,
  upsertPackingPlans,
  packing,
} from "../../tools/escape-packing.mjs"

describe("packing integration (Brief 07)", { skip: !hasPb }, () => {
  let pb
  let stamp
  let kelby
  let scopeA
  let scopeB
  let trip
  let travK
  let travJ
  let days
  let occasions
  let items
  let drafts

  before(async () => {
    pb = await authAdmin()
    stamp = makeStamp()

    const mkUser = async (key) =>
      createUser(pb, {
        email: `pack-${key}-${stamp}@tripplanner.test`,
        password: PASSWORD,
        displayName: `Pack ${key}`,
      })
    kelby = await mkUser("kelby")
    const jill = await mkUser("jill")

    scopeA = await createScope(pb, {
      label: `pack-trip-${stamp}`,
      members: [kelby.id, jill.id],
      editors: [kelby.id, jill.id],
      owners: [kelby.id],
      enabled_modules: ["timeline", "wardrobe"],
    })
    trip = await createTrip(pb, {
      scope: scopeA.id,
      created_by: kelby.id,
      type: "cruise",
      name: `Pack Escape ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
      reservation: "65851725",
    })
    await pb.collection("scopes").update(scopeA.id, { trip: trip.id })
    scopeB = await createScope(pb, {
      label: `pack-couple-${stamp}`,
      trip: trip.id,
      members: [kelby.id, jill.id],
      editors: [kelby.id, jill.id],
      owners: [kelby.id],
      enabled_modules: ["wardrobe"],
    })
    travK = await pb.collection("travelers").create({
      scope: scopeB.id,
      created_by: kelby.id,
      user: kelby.id,
    })
    travJ = await pb.collection("travelers").create({
      scope: scopeB.id,
      created_by: jill.id,
      user: jill.id,
    })

    const dayDrafts = buildEscapeDayDrafts()
    days = []
    for (const d of dayDrafts) {
      days.push(
        await createDay(pb, {
          scope: scopeA.id,
          created_by: kelby.id,
          trip: trip.id,
          date: d.date,
          kind: d.kind,
          place_name: d.place_name || "",
          country: d.country || "",
          currency: d.currency || "",
          segment_time_offset_min: d.segment_time_offset_min,
        })
      )
    }
    const occDrafts = buildEscapeOccasionDrafts(dayDrafts)
    const dayByDate = {}
    for (const d of days) dayByDate[String(d.date).slice(0, 10)] = d
    occasions = []
    for (const o of occDrafts) {
      occasions.push(
        await pb.collection("occasions").create({
          scope: scopeA.id,
          created_by: kelby.id,
          day: dayByDate[o.date].id,
          kind: o.kind,
          label: o.label,
          start: o.start,
          end: o.end,
          dress_code: o.dress_code,
          exposure: o.exposure,
          activity_level: o.activity_level,
        })
      )
    }

    const kelbyRows = itemBodies(ITEM_DEFS.kelby, {
      scopeId: scopeB.id,
      createdBy: kelby.id,
      travelerId: travK.id,
    })
    const jillRows = itemBodies(ITEM_DEFS.jill, {
      scopeId: scopeB.id,
      createdBy: kelby.id,
      travelerId: travJ.id,
    })
    items = []
    for (const row of kelbyRows.concat(jillRows)) {
      items.push(await pb.collection("items").create(row))
    }

    drafts = recommendMappedPlans({
      trip,
      days,
      occasions,
      items,
      travelers: [{ id: travK.id }, { id: travJ.id }],
      scopeId: scopeB.id,
      prefs: { laundry: false },
    })
    assert.ok(
      items.every((row) => row.state == null || row.state === ""),
      "PB items must carry no state field"
    )
  })

  it("expected: fresh seed writes 2 Scope B plans with zero gaps and resolving covers", async () => {
    assert.ok(ITEM_DEFS.kelby.length >= 22 && ITEM_DEFS.kelby.length <= 32)
    assert.ok(ITEM_DEFS.jill.length >= 22 && ITEM_DEFS.jill.length <= 32)
    const result = await upsertPackingPlans(pb, {
      tripId: trip.id,
      scopeId: scopeB.id,
      createdBy: kelby.id,
      plans: drafts,
    })
    assert.equal(result.log.created, 2)
    assert.equal(result.saved.length, 2)
    const occIds = new Set(occasions.map((o) => o.id))
    for (const plan of result.saved) {
      const gaps = Array.isArray(plan.gaps) ? plan.gaps : []
      assert.equal(gaps.length, 0, "zero gaps")
      const lines = Array.isArray(plan.lines) ? plan.lines : []
      assert.ok(lines.length > 0)
      for (const line of lines) {
        assert.ok(line.covers_occasion_ids && line.covers_occasion_ids.length)
        assert.equal(line.covers_occasion_ids.includes("trip:all"), false)
        for (const id of line.covers_occasion_ids) {
          assert.ok(occIds.has(id), "orphan occasion " + id)
        }
      }
    }
  })

  it("edge: re-seed is a no-op and user_edited survives without force", async () => {
    const before = await pb.collection("packing_plans").getFullList({
      filter: pb.filter("scope = {:s}", { s: scopeB.id }),
    })
    const one = before[0]
    await pb.collection("packing_plans").update(one.id, {
      user_edited: true,
      notes: "human keep",
    })
    const again = await upsertPackingPlans(pb, {
      tripId: trip.id,
      scopeId: scopeB.id,
      createdBy: kelby.id,
      plans: drafts,
    })
    assert.equal(again.log.created, 0)
    const edited = await pb.collection("packing_plans").getOne(one.id)
    assert.equal(edited.user_edited, true)
    assert.equal(edited.notes, "human keep")

    const forced = await upsertPackingPlans(pb, {
      tripId: trip.id,
      scopeId: scopeB.id,
      createdBy: kelby.id,
      plans: drafts,
      forcePack: true,
    })
    assert.ok(forced.log.updated >= 1)
    const afterForce = await pb.collection("packing_plans").getOne(one.id)
    assert.equal(afterForce.user_edited, false)
  })

  it("error: unknown occasion key fails closed", () => {
    const plan = {
      lines: [{ covers_occasion_ids: ["no-such-key"] }],
      gaps: [],
    }
    assert.throws(
      () => packing.mapOccasionKeysToIds(plan, { "other|k": "id1" }),
      /unknown occasion/
    )
  })

  it("error: two plan rows for one traveler stops and reports ids", async () => {
    const plans = await pb.collection("packing_plans").getFullList({
      filter: pb.filter("scope = {:s}", { s: scopeB.id }),
    })
    const one = plans[0]
    const clone = await pb.collection("packing_plans").create({
      scope: one.scope,
      created_by: kelby.id,
      trip: one.trip,
      traveler: one.traveler,
      status: "draft",
      user_edited: false,
      lines: [],
    })
    let thrown = null
    try {
      await upsertPackingPlans(pb, {
        tripId: trip.id,
        scopeId: scopeB.id,
        createdBy: kelby.id,
        plans: [
          {
            traveler_id: one.traveler,
            status: "draft",
            lines: [],
            leave_out: [],
            gaps: [],
          },
        ],
      })
    } catch (err) {
      thrown = err
    }
    assert.ok(thrown, "must stop on duplicate grain")
    assert.ok(Array.isArray(thrown.ids) && thrown.ids.length >= 2)
    await pb.collection("packing_plans").delete(clone.id)
  })
})
