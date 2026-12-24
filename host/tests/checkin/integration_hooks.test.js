/**
 * The wired halves of the check-in check (Brief 14 K3, K5, K6, K21).
 *
 * Two seams, because the brief splits the check across two events and neither
 * event can do the other's job:
 *
 *   Seam A  the MODEL hook. `assertCheckinRefs`, routed from
 *           catalog.AFTER_WRITE by dispatch/after_write.js, fires for
 *           `app.save()` as well as for HTTP. This is the security half - it
 *           decides whose slack number crosses a scope boundary - so a
 *           request-only guard would leave every hook-side and tool-side write
 *           open. Driven here through denorm.pb.js's registered model handlers
 *           with a fake app, which is exactly the event `app.save()` delivers.
 *
 *   Seam B  the REQUEST hook. `decideCheckinBody`, routed from
 *           catalog.REQUEST_BODY by dispatch/request_body.js, refuses a
 *           position-shaped body key. It has to live here because a model hook
 *           has no request body: by the time a record exists, PocketBase has
 *           already dropped every key that matched no column.
 *
 * Then the same chain over real HTTP against the gate's PocketBase, where the
 * schema dump proves the K5 half: there is no column a coordinate could land
 * in, whatever any hook does.
 */
import { describe, it, before, beforeEach } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { DEFAULT_ARTWORK_EMAIL } from "../../tools/seed-artwork-client-lib.mjs"
import { repoRoot } from "../support/repo-root.js"
import {
  hasPb,
  bootstrap,
  authUser,
  createUser,
  makeStamp,
  errStatus,
  errText,
  DEFAULT_PASSWORD,
} from "../support/index.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

class ApiError extends Error {
  constructor(name, msg) {
    super(msg)
    this.name = name
    this.value = msg
  }
}

function installGlobals() {
  globalThis.__hooks = hooksDir
  globalThis.BadRequestError = class BadRequestError extends ApiError {
    constructor(msg) {
      super("BadRequestError", msg)
    }
  }
  globalThis.ForbiddenError = class ForbiddenError extends ApiError {
    constructor(msg) {
      super("ForbiddenError", msg)
    }
  }
  globalThis.NotFoundError = class NotFoundError extends ApiError {
    constructor(msg) {
      super("NotFoundError", msg)
    }
  }
}

const registered = { create: [], update: [], createRequest: [], updateRequest: [] }

function collect(list) {
  return function (handler) {
    const tags = Array.prototype.slice.call(arguments, 1)
    list.push({ handler, tags })
  }
}

installGlobals()
globalThis.onBootstrap = () => {}
globalThis.onRecordCreate = collect(registered.create)
globalThis.onRecordUpdate = collect(registered.update)
globalThis.onRecordDelete = () => {}
globalThis.onRecordCreateRequest = collect(registered.createRequest)
globalThis.onRecordUpdateRequest = collect(registered.updateRequest)
globalThis.onRecordDeleteRequest = () => {}
globalThis.onRecordsListRequest = () => {}
globalThis.onRecordViewRequest = () => {}
globalThis.onFileDownloadRequest = () => {}
globalThis.onFileTokenRequest = () => {}
globalThis.onRecordAuthRefreshRequest = () => {}
globalThis.onRealtimeSubscribeRequest = () => {}

require(join(hooksDir, "denorm.pb.js"))

function handlersFor(list, name) {
  return list
    .filter((r) => r.tags.length === 0 || r.tags.indexOf(name) >= 0)
    .map((r) => r.handler)
}

/** The reference shape: Kelby, a traveler, sharing on the party scope. */
function store(over) {
  return Object.assign(
    {
      trips: { t1: {} },
      // "ghost" is a member of the scope with no `users` row behind it, so the
      // Plane 1 author check passes and the dangling-users case below is
      // reachable at all.
      scopes: { s1: { trip: "t1", members: ["kelby", "service", "guest", "ghost"] } },
      days: { d1: { trip: "t1", scope: "s1" } },
      // The stored row an update reads back for the immutability check.
      checkins: { c1: { scope: "s1", created_by: "kelby" } },
      users: {
        kelby: { email: "kelby@tripplanner.test" },
        service: { email: DEFAULT_ARTWORK_EMAIL },
        guest: { email: "guest@tripplanner.test" },
      },
      // Rows keyed by the `user` they name, which is all hasTravelerRow asks.
      travelers: { kelby: {}, service: {} },
    },
    over || {}
  )
}

function fakeApp(rows) {
  return {
    findRecordById(collection, id) {
      const table = rows[collection] || {}
      if (!Object.prototype.hasOwnProperty.call(table, id)) {
        throw new Error("missing " + collection + "/" + id)
      }
      const row = table[id]
      return { id, get: (n) => row[n] }
    },
    findRecordsByFilter(collection, filter, sort, limit, offset, params) {
      assert.equal(collection, "travelers")
      assert.equal(filter, "user = {:user}")
      const table = rows[collection] || {}
      const id = params.user
      return Object.prototype.hasOwnProperty.call(table, id) ? [{ id }] : []
    },
  }
}

/** A model-hook event: no auth, no e.collection - what app.save() delivers. */
function modelEvent(type, fields, rows) {
  const sets = {}
  const calls = { next: 0 }
  const collection = {
    name: "checkins",
    fields: {
      getByName(field) {
        if (field === "scope") return { name: "scope" }
        throw new Error("no field " + field)
      },
    },
  }
  return {
    sets,
    calls,
    e: {
      type,
      app: fakeApp(rows || store()),
      record: {
        id: "c1",
        collection: () => collection,
        get(name) {
          if (Object.prototype.hasOwnProperty.call(sets, name)) return sets[name]
          return fields[name]
        },
        set(name, value) {
          sets[name] = value
        },
      },
      next() {
        calls.next++
      },
    },
  }
}

/** A request-hook event: e.collection and a raw body, which a model hook lacks. */
function requestEvent(collectionName, body, fields) {
  const sets = {}
  const calls = { next: 0 }
  return {
    sets,
    calls,
    e: {
      auth: { id: "kelby" },
      collection: {
        name: collectionName,
        fields: {
          getByName(field) {
            if (field === "scope") return { name: "scope" }
            throw new Error("no field " + field)
          },
        },
      },
      hasSuperuserAuth: () => false,
      requestInfo: () => ({ body }),
      app: fakeApp(store()),
      record: {
        id: "c1",
        get(name) {
          if (Object.prototype.hasOwnProperty.call(sets, name)) return sets[name]
          return (fields || {})[name]
        },
        set(name, value) {
          sets[name] = value
        },
      },
      next() {
        calls.next++
      },
    },
  }
}

function runAll(handlers, ctx) {
  for (const h of handlers) h(ctx.e)
}

const GOOD = {
  id: "c1",
  scope: "s1",
  created_by: "kelby",
  status: "heading_back",
  slack_minutes: 18,
  trip: "t1",
  day: "d1",
}

describe("Seam A: a checkins write through app.save() is checked (C1, C24)", () => {
  beforeEach(() => {
    installGlobals()
  })

  it("registers a model create handler that reaches checkins (expected)", () => {
    assert.ok(handlersFor(registered.create, "checkins").length > 0)
    assert.ok(handlersFor(registered.update, "checkins").length > 0)
  })

  it("commits a well-formed check-in (expected)", () => {
    const ctx = modelEvent("create", GOOD)
    runAll(handlersFor(registered.create, "checkins"), ctx)
    assert.equal(ctx.calls.next, handlersFor(registered.create, "checkins").length)
  })

  it("commits one with no day and no slack (boundary, K8)", () => {
    const ctx = modelEvent("create", {
      id: "c1",
      scope: "s1",
      created_by: "kelby",
      status: "still_out",
      trip: "t1",
    })
    runAll(handlersFor(registered.create, "checkins"), ctx)
    assert.equal(ctx.calls.next, 1)
  })

  it("refuses an author with no travelers row on the app.save() path (error)", () => {
    // The path a request hook cannot see. A tool, a seed script or another
    // hook writing a check-in for a non-traveler is the case Half A exists for.
    const ctx = modelEvent("create", Object.assign({}, GOOD, { created_by: "guest" }))
    assert.throws(
      () => runAll(handlersFor(registered.create, "checkins"), ctx),
      /checkins author must have a travelers row/
    )
    assert.equal(ctx.calls.next, 0, "an unchecked check-in must not commit")
  })

  it("refuses the artwork-client service account even with a travelers row (error)", () => {
    const ctx = modelEvent("create", Object.assign({}, GOOD, { created_by: "service" }))
    assert.throws(
      () => runAll(handlersFor(registered.create, "checkins"), ctx),
      /artwork-client service account/
    )
    assert.equal(ctx.calls.next, 0)
  })

  it("refuses a day that belongs to another trip (error)", () => {
    const rows = store()
    rows.days.d1 = { trip: "t9", scope: "s1" }
    const ctx = modelEvent("create", GOOD, rows)
    assert.throws(
      () => runAll(handlersFor(registered.create, "checkins"), ctx),
      /checkins\.day must belong to checkins\.trip/
    )
  })

  it("refuses a trip that is not the trip of its scope (error)", () => {
    const rows = store()
    rows.scopes.s1 = { trip: "t9", members: ["kelby"] }
    const ctx = modelEvent("create", GOOD, rows)
    assert.throws(
      () => runAll(handlersFor(registered.create, "checkins"), ctx),
      /checkins\.trip must be the trip its scope belongs to/
    )
  })

  it("fails closed when a relation does not resolve (error)", () => {
    // A dangling relation must raise, never degrade into an absent fact the
    // pure table would read as "no opinion" and pass.
    const cases = [
      [{ trip: "nope" }, /checkins\.trip not found/],
      [{ day: "nope" }, /checkins\.day not found/],
      [{ created_by: "ghost" }, /checkins\.created_by not found/],
    ]
    for (const [over, re] of cases) {
      const ctx = modelEvent("create", Object.assign({}, GOOD, over))
      assert.throws(() => runAll(handlersFor(registered.create, "checkins"), ctx), re)
    }
  })

  it("fails closed on a dangling scope when called directly (boundary)", () => {
    // Through the kernel, Plane 1's author check reaches a dangling scope
    // first, so this branch is only reachable by calling the check body on its
    // own - which dispatch/after_write.js is entitled to do. It still must
    // raise rather than read the row as scope-less and pass.
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
    const fields = Object.assign({}, GOOD, { scope: "nope" })
    const record = { id: "c1", get: (n) => fields[n] }
    assert.throws(
      () => lib.assertCheckinRefs(fakeApp(store()), record),
      /checkins\.scope not found/
    )
  })

  it("checks an update through app.save() too (edge)", () => {
    const ctx = modelEvent(
      "update",
      Object.assign({}, GOOD, { status: "not_a_verb" }),
      store()
    )
    assert.throws(
      () => runAll(handlersFor(registered.update, "checkins"), ctx),
      /checkins\.status must be one of/
    )
  })

  it("refuses an app.save() whose travelers lookup is unavailable (boundary)", () => {
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
    assert.throws(
      () => lib.hasTravelerRow({}, "kelby"),
      /travelers lookup unavailable/
    )
    assert.equal(lib.hasTravelerRow(fakeApp(store()), ""), false)
  })
})

describe("Seam B: the request half refuses a position-shaped body key", () => {
  beforeEach(() => {
    installGlobals()
  })

  it("passes a legal create body straight through (expected)", () => {
    const ctx = requestEvent(
      "checkins",
      { status: "at_pier", slack_minutes: 4, trip: "t1", day: "d1" },
      { scope: "s1", trip: "t1" }
    )
    runAll(handlersFor(registered.createRequest, "checkins"), ctx)
    assert.equal(ctx.calls.next, 1)
    assert.equal(ctx.sets.created_by, "kelby", "the request half still stamps the author")
  })

  it("refuses a create body carrying coords (error, K5 guard)", () => {
    const ctx = requestEvent(
      "checkins",
      { status: "at_pier", coords: [36.14, -5.35], trip: "t1" },
      { scope: "s1", trip: "t1" }
    )
    assert.throws(
      () => runAll(handlersFor(registered.createRequest, "checkins"), ctx),
      /rejects position-shaped body key 'coords'/
    )
    assert.equal(ctx.calls.next, 0)
  })

  it("refuses a PATCH body carrying lat and lon (error)", () => {
    const ctx = requestEvent(
      "checkins",
      { lat: 36.14, lon: -5.35 },
      { scope: "s1", trip: "t1" }
    )
    assert.throws(
      () => runAll(handlersFor(registered.updateRequest, "checkins"), ctx),
      /rejects position-shaped body key 'lat'; checkins rejects position-shaped body key 'lon'/
    )
  })

  it("leaves every other collection alone (edge)", () => {
    // The table has one row. A body key that is meaningless on `checkins` is
    // ordinary data elsewhere, and this guard must not reach it.
    const ctx = requestEvent(
      "places",
      { name: "Gibraltar Rock", lat: 36.14, lon: -5.35 },
      { scope: "s1" }
    )
    runAll(handlersFor(registered.createRequest, "places"), ctx)
    assert.equal(ctx.calls.next, 1)
  })

  it("does not fall over on a request with no readable body (boundary)", () => {
    const ctx = requestEvent("checkins", null, { scope: "s1", trip: "t1" })
    runAll(handlersFor(registered.createRequest, "checkins"), ctx)
    assert.equal(ctx.calls.next, 1)
  })

  it("fails loudly on a REQUEST_BODY name with no body (error)", () => {
    const bodyDispatch = require(join(hooksDir, "dispatch/request_body.js"))
    assert.throws(
      () => bodyDispatch.resolveRequestBodyCheck("decideNothing"),
      /REQUEST_BODY names unknown check 'decideNothing'/
    )
    assert.equal(bodyDispatch.validateRequestBodyCatalog(), undefined)
    // A collection with no entry is a no-op, not a throw.
    assert.equal(bodyDispatch.runRequestBodyChecks("places", { lat: 1 }), undefined)
  })
})

/* ------------------------------------------------------ live over real HTTP */

describe("live checkins", { skip: !hasPb }, () => {
  let fx
  let stamp
  let day
  let otherTrip
  let otherDay
  let kelby
  let guest
  let service

  before(async () => {
    stamp = makeStamp()
    fx = await bootstrap({
      prefix: "checkin",
      users: ["kelby", "guest"],
      trip: true,
      sessions: true,
    })
    const admin = fx.admin
    await admin.collection("travelers").create({
      scope: fx.scope.id,
      created_by: fx.users.kelby.id,
      user: fx.users.kelby.id,
    })
    day = await admin.collection("days").create({
      scope: fx.scope.id,
      created_by: fx.users.kelby.id,
      trip: fx.trip.id,
      date: "2026-10-07",
      kind: "port",
      place_name: "Gibraltar",
      segment_time_offset_min: 60,
    })
    otherTrip = await admin.collection("trips").create({
      scope: fx.scope.id,
      created_by: fx.users.kelby.id,
      type: "cruise",
      name: "checkin other " + stamp,
      start: "2027-01-01",
      end: "2027-01-08",
    })
    otherDay = await admin.collection("days").create({
      scope: fx.scope.id,
      created_by: fx.users.kelby.id,
      trip: otherTrip.id,
      date: "2027-01-02",
      kind: "sea",
      segment_time_offset_min: 0,
    })

    // The render account, as it really is: a member of the scope with every
    // right T2 gives a member. Only the email rule keeps it out.
    let serviceUser
    try {
      serviceUser = await createUser(admin, {
        key: "service",
        email: DEFAULT_ARTWORK_EMAIL,
        displayName: "Artwork client",
      })
    } catch (err) {
      const found = await admin
        .collection("users")
        .getFullList({ filter: `email = "${DEFAULT_ARTWORK_EMAIL}"` })
      serviceUser = found[0]
      assert.ok(serviceUser, "could not create or find the artwork-client user")
    }
    const fresh = await admin.collection("scopes").getOne(fx.scope.id)
    await admin.collection("scopes").update(fx.scope.id, {
      members: [...fresh.members, serviceUser.id],
    })
    await admin.collection("travelers").create({
      scope: fx.scope.id,
      created_by: serviceUser.id,
      user: serviceUser.id,
    })

    kelby = fx.sessions.kelby
    guest = fx.sessions.guest
    service = await authUser(DEFAULT_ARTWORK_EMAIL, DEFAULT_PASSWORD, fx.url)
  })

  it("has no column a position could be stored in (expected, K5)", async () => {
    const col = await fx.admin.collections.getOne("checkins")
    const names = col.fields.map((f) => String(f.name).toLowerCase())
    for (const banned of ["lat", "lon", "coords", "line", "name", "ship_time"]) {
      assert.equal(names.includes(banned), false, "checkins has a " + banned + " column")
    }
    assert.equal(
      col.fields.some((f) => f.type === "geoPoint"),
      false
    )
    assert.deepEqual(
      col.indexes.filter((i) => /UNIQUE/i.test(i)),
      [],
      "an append-only table must never refuse an append"
    )
  })

  it("a traveler appends a check-in and it carries created (expected)", async () => {
    const row = await kelby.collection("checkins").create({
      scope: fx.scope.id,
      // Spoofed on purpose: the request half must overwrite it.
      created_by: fx.users.guest.id,
      status: "heading_back",
      slack_minutes: 22,
      trip: fx.trip.id,
      day: day.id,
    })
    assert.equal(row.created_by, fx.users.kelby.id, "created_by must be the caller")
    assert.ok(String(row.created ?? "").length > 0, "checkins.created must be populated")
    assert.notEqual(String(row.created), "1970-01-01 00:00:00.000Z")
    assert.equal(row.status, "heading_back")
    assert.equal(row.slack_minutes, 22)
  })

  it("refuses a body carrying coords, lat or lon (error, K5 guard)", async () => {
    for (const extra of [{ coords: "36,-5" }, { lat: 36.14 }, { lon: -5.35 }]) {
      await assert.rejects(
        () =>
          kelby.collection("checkins").create(
            Object.assign(
              {
                scope: fx.scope.id,
                created_by: fx.users.kelby.id,
                status: "at_pier",
                trip: fx.trip.id,
              },
              extra
            )
          ),
        (err) => {
          assert.equal(errStatus(err), 400, errText(err))
          return true
        },
        JSON.stringify(extra)
      )
    }
  })

  it("refuses a scope member who is not a traveler (error, K16 server half)", async () => {
    await assert.rejects(
      () =>
        guest.collection("checkins").create({
          scope: fx.scope.id,
          created_by: fx.users.guest.id,
          status: "still_out",
          trip: fx.trip.id,
        }),
      (err) => {
        assert.equal(errStatus(err), 400, errText(err))
        assert.match(errText(err), /travelers row/)
        return true
      }
    )
  })

  it("refuses the artwork-client login that owns a travelers row (error)", async () => {
    await assert.rejects(
      () =>
        service.collection("checkins").create({
          scope: fx.scope.id,
          created_by: service.authStore.record.id,
          status: "at_pier",
          trip: fx.trip.id,
        }),
      (err) => {
        assert.equal(errStatus(err), 400, errText(err))
        assert.match(errText(err), /artwork-client service account/)
        return true
      }
    )
  })

  it("refuses a day from another trip (error)", async () => {
    await assert.rejects(
      () =>
        kelby.collection("checkins").create({
          scope: fx.scope.id,
          created_by: fx.users.kelby.id,
          status: "at_pier",
          trip: fx.trip.id,
          day: otherDay.id,
        }),
      (err) => {
        assert.equal(errStatus(err), 400, errText(err))
        assert.match(errText(err), /must belong to checkins\.trip/)
        return true
      }
    )
  })

  it("refuses a trip that is not the trip of its scope (error)", async () => {
    await assert.rejects(
      () =>
        kelby.collection("checkins").create({
          scope: fx.scope.id,
          created_by: fx.users.kelby.id,
          status: "at_pier",
          trip: otherTrip.id,
        }),
      (err) => {
        assert.equal(errStatus(err), 400, errText(err))
        assert.match(errText(err), /trip its scope belongs to/)
        return true
      }
    )
  })

  it("refuses an unknown status verb (error, K7)", async () => {
    await assert.rejects(
      () =>
        kelby.collection("checkins").create({
          scope: fx.scope.id,
          created_by: fx.users.kelby.id,
          status: "sprinting",
          trip: fx.trip.id,
        }),
      (err) => {
        assert.equal(errStatus(err), 400, errText(err))
        return true
      }
    )
  })

  it("refuses even a superuser moving a check-in to another scope (error)", async () => {
    const row = await kelby.collection("checkins").create({
      scope: fx.scope.id,
      created_by: fx.users.kelby.id,
      status: "still_out",
      trip: fx.trip.id,
    })
    const otherScope = await fx.admin.collection("scopes").create({
      label: "checkin-other-" + stamp,
      trip: fx.trip.id,
      members: [fx.users.kelby.id],
      editors: [fx.users.kelby.id],
      owners: [fx.users.kelby.id],
      enabled_modules: ["timeline"],
    })
    await assert.rejects(
      () => fx.admin.collection("checkins").update(row.id, { scope: otherScope.id }),
      (err) => {
        assert.ok([400, 403].includes(errStatus(err)), errText(err))
        return true
      }
    )
  })
})
