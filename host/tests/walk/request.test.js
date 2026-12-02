/**
 * Seam: the walk request tool -> pipeline/coalesce.js + the live walks rows.
 *
 * The tool makes its coalescing decision through the SAME module and the SAME
 * descriptor the hook engine uses, so the two cannot disagree about whether a
 * walk row already exists. That seam is the point of this file; the rest of it
 * is the one thing the tool owns that the engine deliberately does not.
 *
 * THE ELIGIBILITY SPLIT, stated once
 * ----------------------------------
 * The engine's gate is truthiness over `requiredValues ["trip","place_name",
 * "country","all_aboard"]`. Every sea day carries no country; New York
 * (embark) and Barcelona (disembark) carry a country but no all-aboard time,
 * so the fourth name drops them too. The engine enqueues NINE rows over the
 * reference itinerary, and `host/tests/walk/enqueue.test.js` asserts exactly that.
 *
 * The tool's gate is `kind === "port"`, and what it still buys is the single
 * row the engine deliberately accepts: an embark or disembark day whose
 * all_aboard has been filled in. Truthiness cannot tell that row from a shore
 * call and is not meant to. The nine this file pins are the same nine.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { DAY_DEFS, ashoreDefFor } from "../../../kit/data/trips/reference-trip-data.js"
import {
  parseWalkFlags,
  eligibleDays,
  walkEligibility,
  buildWalkRecord,
  decideWalkRequest,
  requestWalk,
} from "../../tools/walk-request-lib.mjs"
import { methodFor, walkLib as loadedLib, methodPack as loadedPack } from "../../tools/walk-hooks.mjs"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const catalog = require(join(root, "host/pb_hooks/catalog.js"))
const walkLib = require(join(root, "host/pb_hooks/assets/walk_lib.js"))
const methodPack = require(join(root, "host/pb_hooks/walk_method_pack.js"))

const SPEC = catalog.WALK_OF.days
const TRIP = "trip1"
const ACTOR = "user1"

/** The nine reference ports, as `days` rows the tool would read back. */
function referenceDays() {
  return DAY_DEFS.map((d, i) => ({
    id: "day" + (i + 1),
    date: d.date,
    kind: d.kind,
    place_name: d.place_name,
    country: d.country,
    // Keyed on kind, exactly as the seed keys it: "" on every day nobody goes
    // ashore on, which is what WALK_DESCRIPTOR.requiredValues now reads.
    all_aboard: ashoreDefFor(d.kind).all_aboard,
    trip: TRIP,
    scope: "scope1",
  }))
}

function halifax(extras = {}) {
  return {
    id: "day3",
    date: "2026-09-28",
    kind: "port",
    place_name: "Halifax",
    country: "Canada",
    all_aboard: "16:30",
    trip: TRIP,
    scope: "scope1",
    ...extras,
  }
}

/**
 * A PocketBase stand-in. No `filter` method, so applyPbFilter takes its
 * fallback branch and the tool's filter string is a real string a test can
 * read - which is how the partition (trip) is checked without a server.
 */
function fakePb(days, walks = [], opts = {}) {
  const dayMap = new Map(days.map((d) => [d.id, d]))
  const walkRows = walks.map((w) => ({ ...w }))
  const filters = []
  let created = 0
  return {
    filters,
    walks: walkRows,
    collection(name) {
      if (name === "days") {
        return {
          getOne: async (id) => {
            const row = dayMap.get(id)
            if (!row) throw new Error("sql: no rows in result set")
            return { ...row }
          },
          getFullList: async () => days.map((d) => ({ ...d })),
        }
      }
      if (name === "walks") {
        return {
          getFullList: async ({ filter } = {}) => {
            filters.push(filter)
            return walkRows.map((w) => ({ ...w }))
          },
          create: async (body) => {
            if (opts.createThrows) throw new Error(opts.createThrows)
            created += 1
            const row = { id: "walk" + created, ...body }
            walkRows.push(row)
            return row
          },
        }
      }
      throw new Error("unexpected collection " + name)
    },
  }
}

describe("walk-hooks", () => {
  it("hands out the same module objects a direct require returns (expected)", () => {
    assert.equal(loadedLib, walkLib)
    assert.equal(loadedPack, methodPack)
  })

  it("resolves the catalog spec's curated method (expected)", () => {
    assert.equal(methodFor(SPEC), methodPack.methods[SPEC.method])
  })

  it("a spec naming a method the pack does not hold fails closed (error)", () => {
    assert.throws(() => methodFor({ method: "pier-to-moon" }), /unknown walk method/)
    assert.throws(() => methodFor({}), /unknown walk method/)
    assert.throws(() => methodFor(null), /unknown walk method/)
  })
})

describe("parseWalkFlags", () => {
  it("reads subject, trip, as and limit (expected)", () => {
    const f = parseWalkFlags([
      "--subject", "days:day3",
      "--trip", TRIP,
      "--as", ACTOR,
      "--limit", "4",
    ])
    assert.equal(f.subject, "days:day3")
    assert.equal(f.trip, TRIP)
    assert.equal(f.as, ACTOR)
    assert.equal(f.limit, 4)
  })

  it("an absent --limit means no cap, and --limit 0 means zero (boundary)", () => {
    assert.equal(parseWalkFlags([]).limit, null)
    assert.equal(parseWalkFlags(["--limit", "0"]).limit, 0)
    assert.equal(parseWalkFlags(["--limit", "banana"]).limit, null)
    assert.equal(parseWalkFlags(null).limit, null)
  })
})

describe("eligibleDays -- the tool's kind test", () => {
  it("the reference itinerary offers exactly nine ports (expected)", () => {
    const ports = eligibleDays(referenceDays())
    assert.equal(ports.length, 9)
    assert.deepEqual(ports.map((d) => d.place_name), [
      "Halifax",
      "Sydney NS",
      "Ponta Delgada",
      "Madeira",
      "Gibraltar",
      "Motril",
      "Melilla",
      "Ibiza",
      "Palma de Mallorca",
    ])
  })

  it("embark, disembark and sea days are all dropped (edge)", () => {
    const dropped = referenceDays().filter((d) => !eligibleDays([d]).length)
    assert.deepEqual(
      [...new Set(dropped.map((d) => d.kind))].sort(),
      ["disembark", "embark", "sea"]
    )
    // New York and Barcelona carry a country. The engine drops them anyway,
    // on all_aboard; this filter drops them on what they are.
    assert.ok(dropped.some((d) => d.place_name === "New York"))
    assert.ok(dropped.some((d) => d.place_name === "Barcelona"))
  })

  it("a missing list or a null day is dropped, not thrown on (boundary)", () => {
    assert.deepEqual(eligibleDays(null), [])
    assert.deepEqual(eligibleDays([null, undefined]), [])
  })
})

describe("walkEligibility", () => {
  it("a port day with trip, place_name and country passes (expected)", () => {
    assert.equal(walkEligibility(halifax()).ok, true)
  })

  it("a sea day is refused by kind before anything else (edge)", () => {
    const got = walkEligibility({ id: "day2", kind: "sea", trip: TRIP })
    assert.equal(got.ok, false)
    assert.match(got.error, /runs no countdown back to the conveyance/)
  })

  it("a port day with no trip quotes requiredValues (error)", () => {
    const got = walkEligibility(halifax({ trip: "" }))
    assert.equal(got.ok, false)
    assert.match(got.error, /trip, place_name, country, all_aboard/)
    assert.match(got.error, /missing trip/)
  })

  it("a relation object counts as present; a null day does not (boundary)", () => {
    assert.equal(walkEligibility(halifax({ trip: { id: TRIP } })).ok, true)
    assert.equal(walkEligibility(null).ok, false)
  })

  it("a row with no kind field at all is refused as not a port (boundary)", () => {
    const got = walkEligibility({ id: "dayX", trip: TRIP })
    assert.equal(got.ok, false)
    assert.match(got.error, /"", which runs no countdown/)
  })

  it("every missing required value is named, not just the first (edge)", () => {
    const got = walkEligibility({ id: "dayX", kind: "port" })
    assert.equal(got.ok, false)
    assert.match(got.error, /missing trip, place_name, country, all_aboard/)
  })

  it("the refusal names the day it means (error)", () => {
    // A trip pass aborts on the first ineligible day. An anonymous refusal
    // leaves the operator opening seventeen day rows by hand to find the one
    // the message meant.
    const got = walkEligibility(halifax({ all_aboard: "" }))
    assert.equal(got.ok, false)
    assert.match(got.error, /days:day3/)
    assert.match(got.error, /Halifax/)
    assert.match(got.error, /missing all_aboard/)
  })

  it("a day with no place_name falls back to its date (edge)", () => {
    const got = walkEligibility({ id: "day9", kind: "port", date: "2026-10-04" })
    assert.equal(got.ok, false)
    assert.match(got.error, /days:day9/)
    assert.match(got.error, /2026-10-04/)
  })

  it("a day with no identity at all still states the rule (boundary)", () => {
    const got = walkEligibility({ kind: "port" })
    assert.equal(got.ok, false)
    assert.match(got.error, /^walks requires /)
  })

  it("an embark day carrying a port all-aboard is the kind gate's one job (edge)", () => {
    // The engine accepts this row: its gate is truthiness over requiredValues,
    // and every one of the four is present (tests/walk/enqueue.test.js pins
    // that it enqueues). The tool refuses it, because an embark day is not a
    // shore call however its window was filled in. This is the whole remaining
    // reason the tool carries a kind test.
    const day = halifax({
      id: "day1",
      kind: "embark",
      place_name: "New York",
      country: "USA",
    })
    const got = walkEligibility(day)
    assert.equal(got.ok, false)
    assert.match(got.error, /"embark", which runs no countdown/)
    assert.ok(day.all_aboard, "the row under test must carry a truthy all_aboard")
  })
})

describe("decideWalkRequest -- the coalescing decision is the hook's", () => {
  it("no rows at all means create (expected)", () => {
    const key = walkLib.subjectKey("days", halifax(), SPEC)
    assert.deepEqual(decideWalkRequest([], TRIP, key), { action: "create" })
  })

  it("an approved row for the same key and trip is a cache hit (edge)", () => {
    const key = walkLib.subjectKey("days", halifax(), SPEC)
    const decision = decideWalkRequest(
      [{ id: "w1", subject_key: key, role: "ashore", status: "approved", trip: TRIP }],
      TRIP,
      key
    )
    assert.equal(decision.action, "noop")
  })

  it("a rejected row is NOT live, so the same port creates again (edge)", () => {
    const key = walkLib.subjectKey("days", halifax(), SPEC)
    const decision = decideWalkRequest(
      [{ id: "w1", subject_key: key, role: "ashore", status: "rejected", trip: TRIP }],
      TRIP,
      key
    )
    assert.equal(decision.action, "create")
  })

  it("a live row that never carried a role is read as this asset's role (edge)", () => {
    const key = walkLib.subjectKey("days", halifax(), SPEC)
    const decision = decideWalkRequest(
      [{ id: "w1", subject_key: key, status: "requested", trip: TRIP }],
      TRIP,
      key
    )
    assert.equal(decision.action, "noop")
  })

  it("a null entry in the live list is dropped, not thrown on (boundary)", () => {
    const key = walkLib.subjectKey("days", halifax(), SPEC)
    assert.deepEqual(decideWalkRequest([null, undefined], TRIP, key), {
      action: "create",
    })
    assert.deepEqual(decideWalkRequest(null, TRIP, key), { action: "create" })
  })

  it("the same port key on ANOTHER trip does not block this one (boundary)", () => {
    const key = walkLib.subjectKey("days", halifax(), SPEC)
    const decision = decideWalkRequest(
      [{ id: "w1", subject_key: key, role: "ashore", status: "approved", trip: "trip2" }],
      TRIP,
      key
    )
    assert.equal(decision.action, "create")
  })
})

describe("buildWalkRecord", () => {
  it("carries every descriptor stamp field plus scope and created_by (expected)", () => {
    const day = halifax()
    const method = methodPack.methods[SPEC.method]
    const filled = walkLib.fillWalkCreate(
      {
        subject_collection: "days",
        subject_id: day.id,
        role: "ashore",
        place_name: day.place_name,
        country: day.country,
        date: day.date,
      },
      SPEC,
      method
    )
    assert.equal(filled.ok, true, (filled.errors || []).join(", "))
    const body = buildWalkRecord({
      day,
      filled,
      tripId: TRIP,
      scope: "scope1",
      createdBy: ACTOR,
    })
    assert.equal(body.subject_collection, "days")
    assert.equal(body.subject_id, "day3")
    assert.equal(body.role, "ashore")
    assert.equal(body.trip, TRIP)
    assert.equal(body.scope, "scope1")
    assert.equal(body.created_by, ACTOR)
    assert.equal(body.status, "requested")
    assert.equal(body.subject_key, "days:canada/halifax")
    assert.equal(body.place_name, "Halifax")
    assert.equal(body.country, "Canada")
    assert.equal(body.method_version, methodPack.pack_version)
    assert.equal(body.prompt_version, methodPack.prompt_version)
    assert.equal(body.prompt_source, "derived")
    assert.equal(body.prompt_hash.length, 64)
    assert.match(body.prompt, /Halifax/)
    assert.equal(typeof body.seed, "number")
    assert.equal(body.attempt, 1)
    // The minutes are the ANSWER, never part of the request.
    assert.equal("walk_min" in body, false)
    assert.equal("taxi_min" in body, false)
    assert.equal("basis" in body, false)
  })

  it("a relation given as an object, a bare id or a number all resolve (boundary)", () => {
    const day = halifax()
    const filled = walkLib.fillWalkCreate(
      {
        subject_collection: "days",
        subject_id: day.id,
        role: "ashore",
        place_name: day.place_name,
        country: day.country,
        date: day.date,
      },
      SPEC,
      methodPack.methods[SPEC.method]
    )
    const shapes = [
      [{ id: TRIP }, TRIP],
      [TRIP, TRIP],
      [7, "7"],
      [null, ""],
    ]
    for (const [tripId, expected] of shapes) {
      const body = buildWalkRecord({ day, filled, tripId, scope: null, createdBy: ACTOR })
      assert.equal(body.trip, expected, JSON.stringify(tripId) + " did not resolve")
    }
  })
})

describe("requestWalk -- one subject", () => {
  it("a port day with no live row writes one requested row (expected)", async () => {
    const pb = fakePb([halifax()])
    const out = await requestWalk(pb, { subject: "days:day3" }, ACTOR)
    assert.equal(out.ok, true, out.error)
    assert.equal(out.rows.length, 1)
    assert.equal(out.rows[0].status, "requested")
    assert.equal(out.rows[0].method_version, methodPack.pack_version)
    assert.match(out.rows[0].prompt, /Halifax, Canada/)
    // The live read is narrowed by trip, key AND role -- the partition (K6
    // shape) is what keeps a second trip's Halifax from reading as live.
    assert.match(pb.filters[0], /trip = "trip1"/)
    assert.match(pb.filters[0], /subject_key = "days:canada\/halifax"/)
    assert.match(pb.filters[0], /role = "ashore"/)
  })

  it("a live approved row is skipped, and nothing is written (edge)", async () => {
    const pb = fakePb(
      [halifax()],
      [
        {
          id: "w1",
          subject_key: "days:canada/halifax",
          role: "ashore",
          status: "approved",
          trip: TRIP,
        },
      ]
    )
    const out = await requestWalk(pb, { subject: "days:day3" }, ACTOR)
    assert.equal(out.ok, true)
    assert.deepEqual(out.rows, [])
    assert.deepEqual(out.skipped, [{ id: "w1", subject_key: "days:canada/halifax" }])
    assert.equal(pb.walks.length, 1)
  })

  it("a rejected row for the same port re-enqueues once (edge)", async () => {
    const pb = fakePb(
      [halifax()],
      [
        {
          id: "w1",
          subject_key: "days:canada/halifax",
          role: "ashore",
          status: "rejected",
          trip: TRIP,
        },
      ]
    )
    const out = await requestWalk(pb, { subject: "days:day3" }, ACTOR)
    assert.equal(out.ok, true)
    assert.equal(out.rows.length, 1)
    assert.equal(pb.walks.length, 2)
  })

  it("a rejected New York is NOT re-enqueued: it never passes the kind test (edge)", async () => {
    const newYork = {
      id: "day1",
      date: "2026-09-26",
      kind: "embark",
      place_name: "New York",
      country: "USA",
      trip: TRIP,
      scope: "scope1",
    }
    const pb = fakePb(
      [newYork],
      [
        {
          id: "w1",
          subject_key: "days:usa/new-york",
          role: "ashore",
          status: "rejected",
          trip: TRIP,
        },
      ]
    )
    const out = await requestWalk(pb, { subject: "days:day1" }, ACTOR)
    assert.equal(out.ok, false)
    assert.match(out.error, /runs no countdown back to the conveyance/)
    assert.equal(pb.walks.length, 1)
  })

  it("a subject naming a day that does not exist fails by name (error)", async () => {
    const pb = fakePb([halifax()])
    const out = await requestWalk(pb, { subject: "days:nope" }, ACTOR)
    assert.equal(out.ok, false)
    assert.match(out.error, /subject not found/)
    assert.equal(pb.walks.length, 0)
  })

  it("a subject collection other than days is refused (error)", async () => {
    const pb = fakePb([halifax()])
    const out = await requestWalk(pb, { subject: "occasions:o1" }, ACTOR)
    assert.equal(out.ok, false)
    assert.match(out.error, /must be days/)
  })

  it("a malformed --subject is refused before any read (error)", async () => {
    const pb = fakePb([halifax()])
    const out = await requestWalk(pb, { subject: "day3" }, ACTOR)
    assert.equal(out.ok, false)
    assert.match(out.error, /collection:id/)
  })

  it("a port day with no trip refuses, quoting requiredValues (error)", async () => {
    const pb = fakePb([halifax({ trip: "" })])
    const out = await requestWalk(pb, { subject: "days:day3" }, ACTOR)
    assert.equal(out.ok, false)
    assert.match(out.error, /trip, place_name, country/)
    assert.equal(pb.walks.length, 0)
  })

  it("no created_by is refused before any read (error)", async () => {
    const pb = fakePb([halifax()])
    const out = await requestWalk(pb, { subject: "days:day3" }, null)
    assert.equal(out.ok, false)
    assert.match(out.error, /created_by required/)
  })

  it("--as stands in for created_by when the caller passes none (edge)", async () => {
    const pb = fakePb([halifax()])
    const out = await requestWalk(pb, { subject: "days:day3", as: "user9" }, null)
    assert.equal(out.ok, true)
    assert.equal(out.rows[0].created_by, "user9")
  })

  it("a day carrying no scope writes a blank one rather than undefined (boundary)", async () => {
    const pb = fakePb([halifax({ scope: undefined })])
    const out = await requestWalk(pb, { subject: "days:day3" }, ACTOR)
    assert.equal(out.ok, true)
    assert.equal(out.rows[0].scope, "")
  })

  it("a method that asks nothing refuses rather than writing a blank prompt (error)", async () => {
    const pb = fakePb([halifax()])
    // A pack entry that exists but has no question renders an empty prompt.
    // A walk row carrying one would reach a provider as "answer this: " and
    // come back with a plausible invention that no basis could contradict.
    const out = await requestWalk(pb, { subject: "days:day3" }, ACTOR, {
      method: { label: "empty", question: "", bounds: {} },
    })
    assert.equal(out.ok, false)
    assert.match(out.error, /prompt is empty/)
    assert.equal(pb.walks.length, 0)
  })

  it("a create that the server rejects is reported, not thrown (error)", async () => {
    const pb = fakePb([halifax()], [], { createThrows: "unique constraint" })
    const out = await requestWalk(pb, { subject: "days:day3" }, ACTOR)
    assert.equal(out.ok, false)
    assert.match(out.error, /unique constraint/)
  })
})

describe("requestWalk -- a whole trip", () => {
  it("the reference itinerary writes exactly nine rows (expected)", async () => {
    const pb = fakePb(referenceDays())
    const out = await requestWalk(pb, { trip: TRIP }, ACTOR)
    assert.equal(out.ok, true, out.error)
    assert.equal(out.rows.length, 9)
    assert.deepEqual(out.rows.map((r) => r.place_name), [
      "Halifax",
      "Sydney NS",
      "Ponta Delgada",
      "Madeira",
      "Gibraltar",
      "Motril",
      "Melilla",
      "Ibiza",
      "Palma de Mallorca",
    ])
    // Every key is distinct, so the unique index has nothing to reject.
    assert.equal(new Set(out.rows.map((r) => r.subject_key)).size, 9)
  })

  it("a second pass over the same trip writes nothing and skips nine (edge)", async () => {
    const days = referenceDays()
    const pb = fakePb(days)
    await requestWalk(pb, { trip: TRIP }, ACTOR)
    const again = await requestWalk(pb, { trip: TRIP }, ACTOR)
    assert.equal(again.ok, true)
    assert.deepEqual(again.rows, [])
    assert.equal(again.skipped.length, 9)
    assert.equal(pb.walks.length, 9)
  })

  it("--limit 1 stops after one row (boundary)", async () => {
    const pb = fakePb(referenceDays())
    const out = await requestWalk(pb, { trip: TRIP, limit: 1 }, ACTOR)
    assert.equal(out.ok, true)
    assert.equal(out.rows.length, 1)
    assert.equal(out.rows[0].place_name, "Halifax")
    assert.equal(pb.walks.length, 1)
  })

  it("--limit 0 writes nothing at all (boundary)", async () => {
    const pb = fakePb(referenceDays())
    const out = await requestWalk(pb, { trip: TRIP, limit: 0 }, ACTOR)
    assert.equal(out.ok, true)
    assert.deepEqual(out.rows, [])
    assert.equal(pb.walks.length, 0)
  })

  it("one ineligible day fails the whole pass rather than half-writing (error)", async () => {
    const days = referenceDays().map((d) =>
      d.place_name === "Gibraltar" ? { ...d, country: "" } : d
    )
    const pb = fakePb(days)
    const out = await requestWalk(pb, { trip: TRIP }, ACTOR)
    assert.equal(out.ok, false)
    assert.match(out.error, /missing country/)
    // And it says WHICH day: the abort enqueues nothing after it, so the
    // message is the only thing pointing at the row to fix.
    assert.match(out.error, /Gibraltar/)
    assert.match(out.error, /days:day12/)
  })

  it("a day row that omits its own trip takes it from --trip (edge)", async () => {
    const days = referenceDays()
      .filter((d) => d.place_name === "Halifax")
      .map((d) => ({ ...d, trip: "" }))
    const pb = fakePb(days)
    const out = await requestWalk(pb, { trip: TRIP }, ACTOR)
    assert.equal(out.ok, true)
    assert.equal(out.rows.length, 1)
    assert.equal(out.rows[0].trip, TRIP)
  })

  it("a trip with no days at all is a green no-op (boundary)", async () => {
    const pb = fakePb([])
    const out = await requestWalk(pb, { trip: TRIP }, ACTOR)
    assert.equal(out.ok, true)
    assert.deepEqual(out.rows, [])
    assert.deepEqual(out.skipped, [])
  })

  it("no created_by is refused before the day read (error)", async () => {
    const pb = fakePb(referenceDays())
    const out = await requestWalk(pb, { trip: TRIP }, "")
    assert.equal(out.ok, false)
    assert.match(out.error, /created_by required/)
  })
})
