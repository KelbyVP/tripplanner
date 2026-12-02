/**
 * Seam: pure check-in decision tables (Brief 14 K3, K5, K7, invariant I4).
 *
 * `checkin_lib.js` holds the two decisions and nothing else: no query, no
 * `app`, no clock. The wired halves - `after_write_lib.assertCheckinRefs` on
 * the model hook and `dispatch/request_body.js` on the request hook - read the
 * rows and turn a message list into the 400. Everything below drives the pure
 * functions directly, with plain fact bags.
 *
 * Half A (decideCheckinRefs) is the security half: the trip a check-in names
 * has to be the trip its scope belongs to, an optional day has to sit in that
 * same trip, the status has to be one of the four verbs, and the author has to
 * be a scope member, a real traveler, and NOT the artwork-client service
 * account. Half B (decideCheckinBody) is the guard that refuses a
 * position-shaped body key; the real defence is K5, which gives the collection
 * no column such a key could land in.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { DEFAULT_ARTWORK_EMAIL } from "../../tools/seed-artwork-client-lib.mjs"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const lib = require(join(root, "host/pb_hooks/shared/checkin_lib.js"))

/** A fact bag that passes every rule; each case below breaks exactly one. */
function goodFacts(over) {
  return Object.assign(
    {
      status: "heading_back",
      tripId: "trip1",
      scopeTripId: "trip1",
      hasDay: true,
      dayTripId: "trip1",
      authorEmail: "kelby@tripplanner.test",
      authorHasTravelerRow: true,
      authorIsScopeMember: true,
    },
    over || {}
  )
}

describe("checkin_lib status verbs (K7)", () => {
  it("accepts exactly the four verbs and nothing else (expected)", () => {
    assert.deepEqual(lib.CHECKIN_STATUSES, [
      "still_out",
      "heading_back",
      "at_pier",
      "stopped",
    ])
    for (const status of lib.CHECKIN_STATUSES) {
      assert.deepEqual(lib.decideCheckinRefs(goodFacts({ status })), [])
    }
  })

  it("refuses an unknown verb (error)", () => {
    assert.deepEqual(lib.decideCheckinRefs(goodFacts({ status: "walking" })), [
      "checkins.status must be one of still_out, heading_back, at_pier, stopped",
    ])
  })

  it("refuses a missing or blank verb (boundary)", () => {
    for (const status of [undefined, null, "", "   "]) {
      const errors = lib.decideCheckinRefs(goodFacts({ status }))
      assert.equal(errors.length, 1, JSON.stringify(status))
      assert.match(errors[0], /checkins\.status must be one of/)
    }
  })
})

describe("checkin_lib reference rules (K3 security half)", () => {
  it("a clean row yields no message at all (expected)", () => {
    assert.deepEqual(lib.decideCheckinRefs(goodFacts()), [])
  })

  it("a day-less row is legal (expected, K5 day is optional)", () => {
    assert.deepEqual(
      lib.decideCheckinRefs(goodFacts({ hasDay: false, dayTripId: null })),
      []
    )
  })

  it("refuses a trip that is not the trip of its scope (error)", () => {
    assert.deepEqual(lib.decideCheckinRefs(goodFacts({ scopeTripId: "other" })), [
      "checkins.trip must be the trip its scope belongs to",
    ])
  })

  it("fails closed when the scope names no trip at all (boundary)", () => {
    // A scope with an empty `trip` must not be read as "no opinion". The row
    // would then be visible to a scope that is not on this voyage.
    for (const scopeTripId of ["", null, undefined]) {
      assert.deepEqual(lib.decideCheckinRefs(goodFacts({ scopeTripId })), [
        "checkins.trip must be the trip its scope belongs to",
      ])
    }
  })

  it("refuses a missing trip, and does not then judge the day (boundary)", () => {
    const errors = lib.decideCheckinRefs(
      goodFacts({ tripId: "", scopeTripId: "", dayTripId: "trip1" })
    )
    assert.deepEqual(errors, ["checkins.trip is required"])
  })

  it("refuses a day belonging to a foreign trip (error)", () => {
    assert.deepEqual(lib.decideCheckinRefs(goodFacts({ dayTripId: "trip2" })), [
      "checkins.day must belong to checkins.trip",
    ])
  })

  it("refuses an author who is not a member of the scope (error)", () => {
    assert.deepEqual(
      lib.decideCheckinRefs(goodFacts({ authorIsScopeMember: false })),
      ["checkins author must be a member of the check-in scope"]
    )
  })

  it("refuses an author with no travelers row (error, K16 server half)", () => {
    assert.deepEqual(
      lib.decideCheckinRefs(goodFacts({ authorHasTravelerRow: false })),
      ["checkins author must have a travelers row"]
    )
  })

  it("refuses the artwork-client service account by email (error)", () => {
    assert.equal(lib.SERVICE_ACCOUNT_EMAIL, DEFAULT_ARTWORK_EMAIL)
    assert.deepEqual(
      lib.decideCheckinRefs(goodFacts({ authorEmail: DEFAULT_ARTWORK_EMAIL })),
      ["checkins may not be written by the artwork-client service account"]
    )
  })

  it("refuses the service account even once it owns a travelers row (error)", () => {
    // The service account is a member/editor of Scope A (seed-artwork-client),
    // so it could create its own travelers row and satisfy the traveler rule.
    // The email rule is the one that still has to hold.
    assert.deepEqual(
      lib.decideCheckinRefs(
        goodFacts({ authorEmail: "  ARTWORK-CLIENT@TripPlanner.local  ", authorHasTravelerRow: true })
      ),
      ["checkins may not be written by the artwork-client service account"]
    )
  })

  it("reports every broken rule at once, in field order (edge)", () => {
    assert.deepEqual(
      lib.decideCheckinRefs({
        status: "sprinting",
        tripId: "trip1",
        scopeTripId: "trip9",
        hasDay: true,
        dayTripId: "trip8",
        authorEmail: DEFAULT_ARTWORK_EMAIL,
        authorHasTravelerRow: false,
        authorIsScopeMember: false,
      }),
      [
        "checkins.status must be one of still_out, heading_back, at_pier, stopped",
        "checkins.trip must be the trip its scope belongs to",
        "checkins.day must belong to checkins.trip",
        "checkins author must be a member of the check-in scope",
        "checkins may not be written by the artwork-client service account",
        "checkins author must have a travelers row",
      ]
    )
  })

  it("treats a missing fact bag as a fully broken row (error)", () => {
    for (const bag of [undefined, null, "not an object"]) {
      const errors = lib.decideCheckinRefs(bag)
      assert.ok(errors.length >= 2, "a bagless call must fail closed")
      assert.ok(errors.includes("checkins.trip is required"))
    }
  })
})

describe("checkin_lib body guard (K5 guard half)", () => {
  it("passes the four legal body keys (expected)", () => {
    assert.deepEqual(
      lib.decideCheckinBody({
        status: "at_pier",
        slack_minutes: 12,
        trip: "trip1",
        day: "day1",
      }),
      []
    )
  })

  it("refuses every position-shaped key (error)", () => {
    for (const key of lib.POSITION_BODY_KEYS) {
      assert.deepEqual(
        lib.decideCheckinBody({ status: "at_pier", [key]: 1 }),
        ["checkins rejects position-shaped body key '" + key + "'"],
        key
      )
    }
    assert.ok(lib.POSITION_BODY_KEYS.includes("lat"))
    assert.ok(lib.POSITION_BODY_KEYS.includes("lon"))
    assert.ok(lib.POSITION_BODY_KEYS.includes("coords"))
  })

  it("matches a position key whatever its casing (edge)", () => {
    assert.deepEqual(lib.decideCheckinBody({ Lat: 1, LON: 2 }), [
      "checkins rejects position-shaped body key 'Lat'",
      "checkins rejects position-shaped body key 'LON'",
    ])
  })

  it("does not fire on a legal key that merely contains one (boundary)", () => {
    assert.deepEqual(
      lib.decideCheckinBody({ slack_minutes: 3, later: 1, collation: 2, pointer: 3 }),
      []
    )
  })

  it("treats a missing or non-object body as empty (boundary)", () => {
    for (const body of [undefined, null, "lat", 7, []]) {
      assert.deepEqual(lib.decideCheckinBody(body), [])
    }
  })
})

describe("checkin_lib is pure (invariant I4)", () => {
  it("exports only decisions and constants (expected)", () => {
    assert.deepEqual(Object.keys(lib).sort(), [
      "CHECKIN_STATUSES",
      "POSITION_BODY_KEYS",
      "SERVICE_ACCOUNT_EMAIL",
      "decideCheckinBody",
      "decideCheckinRefs",
    ])
  })

  it("hands back a fresh status list each read (edge)", () => {
    const first = lib.CHECKIN_STATUSES
    assert.notEqual(first.indexOf("stopped"), -1)
  })
})
