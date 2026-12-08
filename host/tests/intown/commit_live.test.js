/**
 * Live PocketBase integration test for POST /api/tp/intown/commit.
 * Verifies real migrations, hooks, atomic upfront day validation, and
 * persisted intown_itineraries / occasions / activities records.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import {
  hasPb,
  bootstrap,
  createDay,
  errStatus,
  errText,
} from "../support/index.js"

async function statusOfCall(fn) {
  try {
    await fn()
  } catch (err) {
    const s = errStatus(err)
    if (!s) throw new Error("no status on: " + errText(err))
    return s
  }
  throw new Error("expected error was not thrown")
}

describe("POST /api/tp/intown/commit live PocketBase", { skip: !hasPb }, () => {
  let ctx
  let dayRec
  let winRec
  let optExcursion

  before(async () => {
    ctx = await bootstrap({
      prefix: "intown-live",
      users: ["editor", "contrib"],
      owners: ["editor"],
      editors: ["editor"],
      trip: { start: "2026-12-20", end: "2026-12-22" },
      sessions: true,
    })
    dayRec = await createDay(ctx.admin, {
      scope: ctx.scope.id,
      created_by: ctx.users.editor.id,
      trip: ctx.trip.id,
      date: "2026-12-21",
      kind: "port",
      country: "Canada",
    })
    winRec = await ctx.admin.collection("intown_windows").create({
      scope: ctx.scope.id,
      created_by: ctx.users.editor.id,
      trip: ctx.trip.id,
      place_name: "Halifax",
      country: "Canada",
      first_date: "2026-12-21",
      last_date: "2026-12-21",
      day_ids: [dayRec.id],
    })
    optExcursion = await ctx.admin.collection("intown_options").create({
      scope: ctx.scope.id,
      created_by: ctx.users.editor.id,
      window: winRec.id,
      option_id: "halifax-citadel",
      title: "Halifax Citadel National Historic Site",
      kind: "culture",
    })
    await ctx.admin.collection("intown_options").create({
      scope: ctx.scope.id,
      created_by: ctx.users.editor.id,
      window: winRec.id,
      option_id: "bicycle-thief",
      title: "The Bicycle Thief Waterfront Dinner",
      kind: "dining",
      tags: ["dinner", "seafood"],
    })
  })

  it("rejects non-editor contributor with 403", async () => {
    const status = await statusOfCall(() =>
      ctx.sessions.contrib.send("/api/tp/intown/commit", {
        method: "POST",
        body: { window: winRec.id, days: [] },
      })
    )
    assert.equal(status, 403)
  })

  it("rejects unseeded day date with 404 and persists zero partial rows", async () => {
    const status = await statusOfCall(() =>
      ctx.sessions.editor.send("/api/tp/intown/commit", {
        method: "POST",
        body: {
          window: winRec.id,
          days: [
            {
              date: "2026-12-25",
              stops: [{ optionId: optExcursion.id, startMin: 540, endMin: 660 }],
            },
          ],
        },
      })
    )
    assert.equal(status, 404)
    const receipts = await ctx.admin.collection("intown_itineraries").getFullList({
      filter: `scope = "${ctx.scope.id}"`,
    })
    assert.equal(receipts.length, 0)
  })

  it("commits itinerary and persists valid occasions and activities rows", async () => {
    const payload = await ctx.sessions.editor.send("/api/tp/intown/commit", {
      method: "POST",
      body: {
        window: winRec.id,
        split: false,
        total_score: 42,
        days: [
          {
            date: "2026-12-21",
            stops: [
              { optionId: optExcursion.id, startMin: 570, endMin: 690 },
              { optionId: "bicycle-thief", startMin: 1110, endMin: 1200 },
            ],
          },
        ],
      },
    })
    assert.equal(payload.ok, true)
    assert.equal(payload.stops_committed, 2)

    const occasions = await ctx.admin.collection("occasions").getFullList({
      filter: `scope = "${ctx.scope.id}"`,
      sort: "start",
    })
    assert.equal(occasions.length, 2)
    assert.equal(occasions[0].day, dayRec.id)
    assert.equal(occasions[0].kind, "excursion")
    assert.equal(occasions[0].label, "Halifax Citadel National Historic Site")
    assert.equal(occasions[0].start, "09:30")
    assert.equal(occasions[0].end, "11:30")
    assert.equal(occasions[1].day, dayRec.id)
    assert.equal(occasions[1].kind, "dinner")
    assert.equal(occasions[1].label, "The Bicycle Thief Waterfront Dinner")
    assert.equal(occasions[1].start, "18:30")

    const activities = await ctx.admin.collection("activities").getFullList({
      filter: `scope = "${ctx.scope.id}"`,
    })
    assert.equal(activities.length, 2)
    const names = activities.map((a) => a.name).sort()
    assert.deepEqual(names, [
      "Halifax Citadel National Historic Site",
      "The Bicycle Thief Waterfront Dinner",
    ])
    assert.ok(activities.every((a) => a.status === "planned"))
  })
})
