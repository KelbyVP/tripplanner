/**
 * A caption worker pass must not cross trips or scopes (RR-01), and failRow
 * must not replace an approved caption (RR-08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { runPass } from "../../tools/caption-worker.mjs"
import { generateLoop } from "../../tools/caption-worker-lib.mjs"
import { applyPbFilter } from "../../tools/artwork-request-lib.mjs"
import { requestedCaption, halifaxSnapshot, store } from "./worker_support.js"

const SENTENCE = "We sat on the rail."

function dayRow(extra = {}) {
  return {
    id: "day3",
    date: "2026-09-28",
    kind: "port",
    place_name: "Halifax",
    country: "Canada",
    currency: "CAD",
    segment_time_offset_min: -180,
    trip: "tripA",
    scope: "scopeA",
    ...extra,
  }
}

function memoryPb(captions, extra = {}) {
  const day = extra.day || dayRow()
  const tripId = day.trip && typeof day.trip === "object" ? day.trip.id : day.trip || ""
  const tripStart = Object.prototype.hasOwnProperty.call(extra, "tripStart")
    ? extra.tripStart
    : "2026-09-26"
  const tripRecord =
    extra.omitTrip || !tripId
      ? null
      : { id: tripId, start: tripStart, scope: "scopeA" }
  const tables = {
    captions: new Map(captions.map((r) => [r.id, { ...r }])),
    days: new Map([[day.id, { ...day }]]),
    trips: new Map(tripRecord ? [[tripId, tripRecord]] : []),
    occasions: new Map((extra.occasions || []).map((r) => [r.id, { ...r }])),
  }
  const lists = []
  const filterCalls = []
  const pb = {
    collection(name) {
      const map = tables[name]
      return {
        async getFullList(opts) {
          const filter = opts && opts.filter ? String(opts.filter) : ""
          lists.push({ collection: name, filter })
          const rows = [...map.values()].map((r) => ({ ...r }))
          if (extra.nullCaption && name === "captions") rows.push(null)
          return rows
        },
        async getOne(id) {
          const row = map.get(id)
          if (!row) throw new Error("missing " + name + " " + id)
          return { ...row }
        },
        async update(id, patch) {
          const next = { ...(map.get(id) || { id }), ...patch }
          map.set(id, next)
          return { ...next }
        },
      }
    },
  }
  if (extra.sdkFilter) {
    pb.filter = (expr, params) => {
      filterCalls.push({ expr, params: { ...(params || {}) } })
      return applyPbFilter(null, expr, params)
    }
  }
  return { pb, lists, filterCalls, stored: (id) => tables.captions.get(id) }
}

function provider(text) {
  return {
    id: "fake",
    generate: async () => ({ text, model_id: "fake" }),
  }
}

async function pass(pb, text) {
  await runPass({ maxCaptions: 1, leaseMinutes: 10, hold: false }, provider(text || SENTENCE), pb)
}

describe("caption supersede and ledger stay in one trip and one scope", () => {
  it("does not supersede the same subject_key on another trip or scope (error)", async () => {
    const fresh = requestedCaption("new", {
      trip: { id: "tripA" },
      scope: { id: "scopeA" },
      subject_key: "days:2026-09-28",
      role: "hero",
    })
    const { pb, stored } = memoryPb([
      fresh,
      requestedCaption("oldSame", {
        status: "approved",
        text: "Fog sat over the pier.",
        trip: "tripA",
        scope: "scopeA",
        subject_key: "days:2026-09-28",
        role: "hero",
      }),
      requestedCaption("otherTrip", {
        status: "approved",
        text: "Birds left before noon.",
        trip: "tripB",
        scope: "scopeA",
        subject_key: "days:2026-09-28",
        role: "hero",
      }),
      requestedCaption("otherScope", {
        status: "approved",
        text: "Coffee cooled by the glass.",
        trip: "tripA",
        scope: "scopeB",
        subject_key: "days:2026-09-28",
        role: "hero",
      }),
      requestedCaption("otherRole", {
        status: "approved",
        text: "The band played one song.",
        trip: "tripA",
        scope: "scopeA",
        subject_key: "days:2026-09-28",
        role: "card",
      }),
      requestedCaption("publishedOther", {
        status: "published",
        text: "Night came in early.",
        trip: "tripB",
        scope: "scopeB",
        subject_key: "days:2026-09-28",
        role: "hero",
      }),
    ])
    await pass(pb)
    assert.equal(stored("new").status, "approved")
    assert.equal(stored("oldSame").status, "superseded")
    assert.equal(stored("otherTrip").status, "approved")
    assert.equal(stored("otherScope").status, "approved")
    assert.equal(stored("otherRole").status, "approved")
    assert.equal(stored("publishedOther").status, "published")
  })

  it("does not let another trip or scope into the uniqueness ledger (error)", async () => {
    const { pb, stored } = memoryPb([
      requestedCaption("new", {
        trip: { id: "tripA" },
        scope: { id: "scopeA" },
      }),
      requestedCaption("otherTrip", {
        status: "approved",
        text: SENTENCE,
        trip: "tripB",
        scope: "scopeB",
        subject_key: "days:2026-09-27",
        role: "hero",
      }),
      requestedCaption("otherScope", {
        status: "approved",
        text: SENTENCE,
        trip: "tripA",
        scope: "scopeB",
        subject_key: "days:2026-09-26",
        role: "hero",
      }),
    ])
    await pass(pb)
    assert.equal(stored("new").status, "approved", stored("new").error)
    assert.equal(stored("otherTrip").status, "approved")
    assert.equal(stored("otherScope").status, "approved")
  })

  it("still rejects a sentence already used in the same trip and scope (expected)", async () => {
    const { pb, stored } = memoryPb([
      requestedCaption("new", { trip: "tripA", scope: "scopeA" }),
      requestedCaption("peer", {
        status: "approved",
        text: SENTENCE,
        trip: "tripA",
        scope: "scopeA",
        subject_key: "days:2026-09-27",
        role: "hero",
      }),
    ])
    await pass(pb)
    assert.equal(stored("new").status, "failed")
    assert.match(stored("new").error, /uniqueness|jaccard|bigram/)
    assert.equal(stored("peer").status, "approved")
  })
})

describe("caption snapshot edges", () => {
  it("approves when the day has no trip and occasions omit a label", async () => {
    const day = dayRow({ trip: "" })
    const { pb, stored } = memoryPb(
      [requestedCaption("new", { trip: "", scope: "scopeA" })],
      {
        day,
        occasions: [
          { id: "o1", label: "Sail", kind: "meal", start: "12:00" },
          { id: "o2", kind: "transit", start: "16:00" },
        ],
      }
    )
    await pass(pb)
    assert.equal(stored("new").status, "approved", stored("new").error)
  })

  it("approves when the trip row is missing", async () => {
    const day = dayRow({ trip: "gone" })
    const { pb, stored } = memoryPb(
      [requestedCaption("new", { trip: "gone", scope: "scopeA" })],
      { day, omitTrip: true }
    )
    await pass(pb)
    assert.equal(stored("new").status, "approved", stored("new").error)
  })

  it("approves when the trip start is blank", async () => {
    const day = dayRow()
    const { pb, stored } = memoryPb(
      [requestedCaption("new", { trip: "tripA", scope: "scopeA" })],
      { day, tripStart: "" }
    )
    await pass(pb)
    assert.equal(stored("new").status, "approved", stored("new").error)
  })

  it("supersedes a published same-key row and skips a null and a review row", async () => {
    const fresh = requestedCaption("new", {
      trip: "tripA",
      scope: "scopeA",
      subject_key: "days:2026-09-28",
      role: "hero",
    })
    const { pb, stored } = memoryPb(
      [
        fresh,
        requestedCaption("publishedSame", {
          status: "published",
          text: "Night came in early.",
          trip: "tripA",
          scope: "scopeA",
          subject_key: "days:2026-09-28",
          role: "",
        }),
        requestedCaption("reviewSame", {
          status: "review",
          text: "Still in review.",
          trip: "tripA",
          scope: "scopeA",
          subject_key: "days:2026-09-28",
          role: "hero",
        }),
        requestedCaption("otherDay", {
          status: "approved",
          text: "A different day entirely.",
          trip: "tripA",
          scope: "scopeA",
          subject_key: "days:2026-09-01",
          role: "hero",
        }),
        requestedCaption("blankText", {
          status: "approved",
          text: "",
          trip: "tripA",
          scope: "scopeA",
          subject_key: "days:2026-09-02",
          role: "hero",
        }),
      ],
      { nullCaption: true }
    )
    await pass(pb)
    assert.equal(stored("new").status, "approved", stored("new").error)
    assert.equal(stored("publishedSame").status, "superseded")
    assert.equal(stored("reviewSame").status, "review")
    assert.equal(stored("otherDay").status, "approved")
    assert.equal(stored("blankText").status, "approved")
  })
})

describe("caption list filters escape quotes", () => {
  it("sends quote-bearing ids through pb.filter (error)", async () => {
    const day = dayRow({ id: 'da"y', trip: 'tr"ip', scope: 'sc"ope' })
    const { pb, filterCalls } = memoryPb(
      [
        requestedCaption("new", {
          subject_id: day.id,
          trip: { id: 'tr"ip' },
          scope: { id: 'sc"ope' },
        }),
      ],
      { day, sdkFilter: true }
    )
    await pass(pb)
    assert.ok(filterCalls.length >= 3, "expected day, occasion, and caption filters")
    assert.ok(filterCalls.every((c) => String(c.expr).includes("{:")))
    assert.ok(filterCalls.every((c) => !String(c.expr).includes('"')))
    assert.ok(filterCalls.some((c) => c.params.trip === 'tr"ip'))
    assert.ok(filterCalls.some((c) => c.params.scope === 'sc"ope'))
    assert.ok(filterCalls.some((c) => c.params.day === 'da"y'))
  })

  it("escapes quotes when the client has no filter helper (error)", async () => {
    const day = dayRow({ id: 'da"y', trip: 'tr"ip', scope: 'sc"ope' })
    const { pb, lists, stored } = memoryPb(
      [
        requestedCaption("new", {
          subject_id: day.id,
          trip: 'tr"ip',
          scope: 'sc"ope',
        }),
      ],
      { day }
    )
    await pass(pb)
    assert.equal(stored("new").status, "approved", stored("new").error)
    const scoped = lists.filter(
      (l) => l.collection === "captions" && l.filter.includes("scope")
    )
    assert.ok(scoped.length >= 1)
    assert.ok(scoped.every((l) => l.filter.includes('tr\\"ip') && l.filter.includes('sc\\"ope')))
    const days = lists.filter((l) => l.collection === "days" && l.filter)
    const occasions = lists.filter((l) => l.collection === "occasions" && l.filter)
    assert.ok(days.some((l) => l.filter.includes('tr\\"ip')))
    assert.ok(occasions.some((l) => l.filter.includes('da\\"y')))
  })
})

describe("failRow leaves an approved caption unchanged", () => {
  it("does not write failed over approved (error)", async () => {
    const s = store([
      requestedCaption("r1", {
        status: "generating",
        provider_fails: 2,
        lease_token: "held",
        lease_expires: "2099-01-01T00:00:00.000Z",
      }),
    ])
    let reads = 0
    const log = []
    await generateLoop({
      row: { ...s.get("r1") },
      provider: {
        id: "fake",
        generate: async () => {
          throw new Error("provider timed out")
        },
      },
      updateRow: s.updateRow,
      getRow: async (id) => {
        reads += 1
        if (reads >= 2) {
          await s.updateRow(id, { status: "approved", text: "Kept on purpose." })
        }
        return s.getRow(id)
      },
      loadSnapshot: async () => halifaxSnapshot("abc"),
      loadLedger: async () => [],
      log,
    })
    assert.equal(s.get("r1").status, "approved")
    assert.equal(s.get("r1").text, "Kept on purpose.")
    assert.equal(s.get("r1").error || "", "")
    assert.ok(log.some((l) => l.result === "skipped" && l.error === "already approved"))
  })

  it("still fails a generating row (expected)", async () => {
    const s = store([
      requestedCaption("r1", {
        status: "generating",
        provider_fails: 2,
        lease_token: "held",
        lease_expires: "2099-01-01T00:00:00.000Z",
      }),
    ])
    await generateLoop({
      row: { ...s.get("r1") },
      provider: {
        id: "fake",
        generate: async () => {
          throw new Error("provider timed out")
        },
      },
      updateRow: s.updateRow,
      getRow: s.getRow,
      loadSnapshot: async () => halifaxSnapshot("abc"),
      loadLedger: async () => [],
      log: [],
    })
    assert.equal(s.get("r1").status, "failed")
    assert.match(s.get("r1").error, /provider timed out/)
  })
})
