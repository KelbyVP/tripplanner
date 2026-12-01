/**
 * Seam: a day write -> the derivation engine -> one walks row.
 *
 * The engine half is exercised against a fake database so the reference
 * itinerary can be walked deterministically; the tail of the file does the same
 * thing against a live PocketBase, where the scope kernel and the unique index
 * are real.
 *
 * The embark/disembark residual is CLOSED, and closed on the truthiness gate
 * rather than on a kind test. New York (embark) and Barcelona (disembark) carry
 * a country, so `country` never separated them from the nine shore stops; what
 * does separate them is `days.all_aboard`, which `ashoreDefFor` writes only for
 * kind "port" (ASHORE_NONE leaves it ""). `all_aboard` is now the fourth name
 * in `requiredValues`, so the engine and the request tool agree on the same
 * nine days without the engine ever reading `kind`.
 *
 * The bound on that gate: `dirtyOn` stays ["country", "place_name"] on purpose,
 * so a day that gains an all-aboard time later, with its port unmoved, is not
 * re-enqueued by the day write itself. A full pass of host/tools/walk-request.mjs
 * picks it up; walk minutes are a property of the place, and a Brief 12
 * ashore-time edit must not churn a walk row.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readdirSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

import { DAY_DEFS, ashoreDefFor } from "../../../kit/data/trips/reference-trip-data.js"
import { repoRoot } from "../support/repo-root.js"
import {
  hasPb,
  authAdmin,
  createUser,
  createScope,
  createTrip,
  createDay,
  makeStamp,
  errStatus,
  errText,
  DEFAULT_PASSWORD as PASSWORD,
} from "../support/index.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const engine = require(join(hooksDir, "pipeline/enqueue.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const walkLib = require(join(hooksDir, "assets/walk_lib.js"))

const D = descriptors.WALK_DESCRIPTOR
const SPEC = catalog.WALK_OF.days
const DEPS = { promptLib: walkLib, catalog: catalog }
const TRIP = "trip1"

function rec(fields, collectionName) {
  return {
    id: fields.id,
    get(name) {
      return name === "id" ? fields.id : fields[name]
    },
    collection() {
      return { name: collectionName || "days" }
    },
  }
}

function halifax(over) {
  return {
    id: "day3",
    trip: TRIP,
    date: "2026-09-28",
    kind: "port",
    place_name: "Halifax",
    country: "Canada",
    all_aboard: "16:30",
    scope: "scopeA",
    created_by: "user1",
    ...(over || {}),
  }
}

/** A fake database whose `walks` list grows as the engine saves into it. */
function fakeApp() {
  const saved = []
  const app = {
    saved: saved,
    walks: [],
    findAllRecords(name) {
      if (name === "walks") return app.walks.map((w) => rec(w, "walks"))
      return []
    },
    findRecordsByFilter() {
      return []
    },
    findRecordById(collection, id) {
      throw new Error("no " + collection + "/" + id)
    },
    findCollectionByNameOrId(name) {
      return { name: name || "walks" }
    },
    save(record) {
      saved.push(record)
      if (record._f) app.walks.push({ id: "walk" + app.walks.length, ...record._f })
    },
  }
  return app
}

function withRecordType(fn) {
  const previous = globalThis.Record
  globalThis.Record = function Record() {
    this._f = {}
    this.set = (k, v) => {
      this._f[k] = v
    }
    this.get = (k) => this._f[k]
  }
  try {
    return fn()
  } finally {
    globalThis.Record = previous
  }
}

function enqueueDay(app, row, previous) {
  return engine.enqueue(app, D, "days", rec(row), previous ? rec(previous) : null, DEPS)
}

describe("a port day enqueues one walk row", () => {
  it("stamps the key, the place, the trip and the scope (expected)", () => {
    withRecordType(() => {
      const app = fakeApp()
      const out = enqueueDay(app, halifax())
      assert.equal(out.ok, true, out.error)
      assert.equal(out.action, "create")
      assert.equal(app.saved.length, 1)
      const row = app.saved[0]
      assert.equal(row.get("status"), "requested")
      assert.equal(row.get("subject_collection"), "days")
      assert.equal(row.get("subject_id"), "day3")
      assert.equal(row.get("role"), "ashore")
      assert.equal(row.get("subject_key"), "days:canada/halifax")
      assert.equal(row.get("trip"), TRIP)
      assert.equal(row.get("place_name"), "Halifax")
      assert.equal(row.get("country"), "Canada")
      assert.equal(row.get("scope"), "scopeA")
      assert.equal(row.get("created_by"), "user1")
      assert.equal(row.get("method_version"), "2026.08.1")
      assert.equal(String(row.get("prompt_hash")).length, 64)
      assert.match(String(row.get("prompt")), /Halifax/)
      // The minutes are the ANSWER, not the request. A requested row carries
      // none, so a reviewer can never approve a number nobody produced.
      assert.equal(row.get("walk_min"), undefined)
      assert.equal(row.get("taxi_min"), undefined)
      assert.equal(row.get("basis"), undefined)
    })
  })

  it("the reference itinerary produces 9 rows, one per shore stop (expected)", () => {
    withRecordType(() => {
      const app = fakeApp()
      assert.equal(DAY_DEFS.length, 17)
      DAY_DEFS.forEach((def, i) => {
        enqueueDay(app, {
          id: "day" + i,
          trip: TRIP,
          scope: "scopeA",
          created_by: "user1",
          date: def.date,
          kind: def.kind,
          place_name: def.place_name,
          country: def.country,
          // The seeded window, keyed on kind exactly as the seed keys it.
          all_aboard: ashoreDefFor(def.kind).all_aboard,
        })
      })
      const ports = app.walks.map((w) => w.place_name).sort()
      assert.equal(app.walks.length, 9)
      assert.deepEqual(ports, [
        "Gibraltar",
        "Halifax",
        "Ibiza",
        "Madeira",
        "Melilla",
        "Motril",
        "Palma de Mallorca",
        "Ponta Delgada",
        "Sydney NS",
      ])
      // Embark and disembark carry a country, so `country` never excluded them.
      // ASHORE_NONE leaves all_aboard "" on both, and that is the name the
      // truthiness gate drops them on - no kind test in the engine.
      for (const name of ["New York", "Barcelona"]) {
        assert.equal(ports.includes(name), false, "a non-call day enqueued: " + name)
      }
      // Not one sea day. Every one of them carries country "" as well.
      const seaNames = DAY_DEFS.filter((d) => d.kind === "sea").map((d) => d.place_name)
      for (const name of seaNames) {
        assert.equal(ports.includes(name), false, "a sea day enqueued: " + name)
      }
      assert.equal(seaNames.length, 6)
      // The engine's nine and the request tool's nine are the same nine.
      const toolPorts = DAY_DEFS.filter((d) => d.kind === "port").map((d) => d.place_name)
      assert.deepEqual(ports, toolPorts.slice().sort())
    })
  })

  it("a re-save that does not move the place enqueues nothing (edge)", () => {
    withRecordType(() => {
      const app = fakeApp()
      const previous = halifax()
      // dirtyOn is ["country", "place_name"]. A Brief 12 ashore-time edit and a
      // date fix both leave the walk row alone; defaulting dirtyOn to `facts`
      // would have re-enqueued on both.
      const ashore = enqueueDay(app, halifax({ all_aboard: "17:00" }), previous)
      assert.equal(ashore.skipped, true)
      assert.equal(ashore.action, "noop")
      const dated = enqueueDay(app, halifax({ date: "2026-09-29" }), previous)
      assert.equal(dated.skipped, true)
      assert.equal(app.saved.length, 0)
      // A port rename is a different place, so that one does enqueue.
      const moved = enqueueDay(app, halifax({ place_name: "Sydney NS" }), previous)
      assert.equal(moved.ok, true, moved.error)
      assert.equal(moved.action, "create")
    })
  })

  it("skip-if-live: a live row holds the key, a rejected one does not (edge)", () => {
    withRecordType(() => {
      const app = fakeApp()
      assert.equal(enqueueDay(app, halifax()).action, "create")
      const second = enqueueDay(app, halifax({ id: "day99" }))
      assert.equal(second.skipped, true)
      assert.equal(app.walks.length, 1)
      for (const status of ["generating", "review", "approved", "published"]) {
        app.walks[0].status = status
        assert.equal(enqueueDay(app, halifax({ id: "day98" })).skipped, true, status)
      }
      for (const status of ["rejected", "failed", "superseded"]) {
        app.walks = [{ ...app.walks[0], status: status }]
        const out = enqueueDay(app, halifax({ id: "day97" }))
        assert.equal(out.ok, true, status + ": " + out.error)
        assert.equal(out.action, "create", status)
        app.walks = [app.walks[0]]
      }
    })
  })

  it("another trip's live row does not hold this trip's key (edge)", () => {
    withRecordType(() => {
      const app = fakeApp()
      assert.equal(enqueueDay(app, halifax()).action, "create")
      // Without the trip partition - and without `trip` in rowFields for the
      // thin row to carry - trip2 would silently never enqueue.
      const other = enqueueDay(app, halifax({ id: "day4", trip: "trip2" }))
      assert.equal(other.ok, true, other.error)
      assert.equal(other.action, "create")
      assert.equal(app.walks.length, 2)
    })
  })

  it("a malformed day with a port but no country enqueues nothing (boundary)", () => {
    withRecordType(() => {
      const app = fakeApp()
      // requiredValues truthiness, not a kind test: this row says kind "port".
      assert.equal(enqueueDay(app, halifax({ country: "" })).skipped, true)
      assert.equal(enqueueDay(app, halifax({ place_name: "" })).skipped, true)
      assert.equal(enqueueDay(app, halifax({ trip: "" })).skipped, true)
      assert.equal(enqueueDay(app, halifax({ id: "" })).skipped, true)
      assert.equal(app.saved.length, 0)
    })
  })

  it("a day with no all_aboard is not eligible (boundary)", () => {
    withRecordType(() => {
      const app = fakeApp()
      // The discriminator Brief 12 created. A day nobody goes ashore on has no
      // all-aboard time, so there is no walk to request - and the row still
      // says kind "port" here, so nothing but truthiness is doing the work.
      assert.equal(enqueueDay(app, halifax({ all_aboard: "" })).skipped, true)
      assert.equal(enqueueDay(app, halifax({ all_aboard: undefined })).skipped, true)
      assert.equal(app.saved.length, 0)
      // Embark and disembark, verbatim from the seed: a country and a port
      // name, and no all-aboard time.
      const none = ashoreDefFor("embark")
      assert.equal(none.all_aboard, "")
      const embark = enqueueDay(
        app,
        halifax({ id: "day0", kind: "embark", place_name: "New York", country: "USA", ...none })
      )
      assert.equal(embark.skipped, true)
      assert.equal(app.saved.length, 0)
      // And the same row with the seeded port window does enqueue, so the gate
      // is all_aboard and not the port name.
      const ashore = enqueueDay(
        app,
        halifax({
          id: "day0",
          kind: "embark",
          place_name: "New York",
          country: "USA",
          ...ashoreDefFor("port"),
        })
      )
      assert.equal(ashore.ok, true, ashore.error)
      assert.equal(ashore.action, "create")
    })
  })

  it("a failed live read is reported, never read as no duplicate (error)", () => {
    withRecordType(() => {
      const app = fakeApp()
      app.findAllRecords = () => {
        throw new Error("database unavailable")
      }
      const out = enqueueDay(app, halifax())
      assert.equal(out.ok, false)
      assert.match(out.error, /database unavailable/)
      assert.equal(app.saved.length, 0)
    })
  })

  it("one days write drives all three descriptors off one engine (expected, I3)", () => {
    withRecordType(() => {
      const app = fakeApp()
      const lines = []
      const out = engine.runAll(app, rec(halifax(), "days"), null, (l) => lines.push(l), "create")
      const roles = app.saved.map((r) => r.get("role")).sort()
      assert.deepEqual(roles, ["ashore", "hero", "postcard"])
      assert.equal(out.length, 3)
      for (const r of out) assert.equal(r.ok, true, r.error)
      assert.deepEqual(lines, [])
    })
  })
})

describe("no third copy of the wired half comes back (I3)", () => {
  it("there is no walk.pb.js (expected)", () => {
    // artwork.pb.js and caption.pb.js are per-asset REQUEST-PATH hooks. A third
    // would be a third hand copy of that shape with nothing gating it: jscpd
    // may or may not reach it and twin_parity reads .mjs only. Walk rows are
    // written by derive.pb.js and by superuser tools; no client code creates
    // one, and T1 already gives read to scope members and write to editors.
    assert.equal(existsSync(join(hooksDir, "walk.pb.js")), false)
    const perAsset = readdirSync(hooksDir).filter((n) => /^walk.*\.pb\.js$/.test(n))
    assert.deepEqual(perAsset, [])
  })

  it("exactly one .pb.js still registers after-success derivation (expected)", () => {
    const wired = readdirSync(hooksDir).filter((n) => {
      if (!n.endsWith(".pb.js")) return false
      const body = readFileSync(join(hooksDir, n), "utf8")
      return /pipeline\/enqueue\.js/.test(body) && /onRecordAfterCreateSuccess/.test(body)
    })
    assert.deepEqual(wired, ["derive.pb.js"])
    const hook = readFileSync(join(hooksDir, "derive.pb.js"), "utf8")
    assert.doesNotMatch(hook, /walks|walk_lib/)
  })
})

describe("a live day write enqueues a live walk row", { skip: !hasPb }, () => {
  let admin
  let scope
  let otherScope
  let trip
  let otherTrip
  let stamp

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
    const kelby = await createUser(admin, {
      email: `walk-kelby-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Walk Kelby",
    })
    scope = await createScope(admin, {
      label: `walk-a-${stamp}`,
      members: [kelby.id],
      editors: [kelby.id],
      owners: [kelby.id],
      enabled_modules: ["timeline"],
    })
    trip = await createTrip(admin, {
      scope: scope.id,
      created_by: kelby.id,
      type: "cruise",
      name: `Walk Escape ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    await admin.collection("scopes").update(scope.id, { trip: trip.id })
    otherScope = await createScope(admin, {
      label: `walk-b-${stamp}`,
      members: [kelby.id],
      editors: [kelby.id],
      owners: [kelby.id],
      enabled_modules: ["timeline"],
    })
    // days is in PARENT_OF, so a day takes its scope from its TRIP, never from
    // the scope the caller names. A day in another scope therefore needs a trip
    // in that scope.
    otherTrip = await createTrip(admin, {
      scope: otherScope.id,
      created_by: kelby.id,
      type: "cruise",
      name: `Walk Escape B ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    await admin.collection("scopes").update(otherScope.id, { trip: otherTrip.id })
  })

  async function walksFor(subjectId) {
    return admin.collection("walks").getFullList({ filter: `subject_id = "${subjectId}"` })
  }

  it("creates one requested row in the day's own scope (expected)", async () => {
    const day = await createDay(admin, {
      scope: scope.id,
      created_by: trip.created_by,
      trip: trip.id,
      date: "2026-09-28",
      kind: "port",
      place_name: `Halifax ${stamp}`,
      country: "Canada",
      // The fourth requiredValue. A day with no all-aboard time is not a shore
      // stop, so the live path needs it too.
      all_aboard: "16:30",
    })
    const rows = await walksFor(day.id)
    assert.equal(rows.length, 1, "a port day did not enqueue exactly one walk row")
    assert.equal(rows[0].status, "requested")
    assert.equal(rows[0].scope, scope.id)
    assert.equal(rows[0].trip, trip.id)
    assert.equal(rows[0].role, "ashore")
    assert.equal(rows[0].place_name, `Halifax ${stamp}`)
    assert.equal(rows[0].country, "Canada")
    // 012's autodate pair, on the collection the comparators will sort on.
    assert.ok(rows[0].created, "walks row has no created stamp")
    assert.ok(rows[0].updated, "walks row has no updated stamp")
  })

  it("a sea day enqueues nothing (boundary)", async () => {
    const day = await createDay(admin, {
      scope: scope.id,
      created_by: trip.created_by,
      trip: trip.id,
      date: "2026-09-30",
      kind: "sea",
      place_name: `Atlantic crossing ${stamp}`,
      country: "",
    })
    assert.deepEqual(await walksFor(day.id), [])
  })

  it("scope is required, and immutable once set, superuser included (error)", async () => {
    const day = await createDay(admin, {
      scope: scope.id,
      created_by: trip.created_by,
      trip: trip.id,
      date: "2026-10-06",
      kind: "port",
      place_name: `Madeira ${stamp}`,
      country: "Portugal",
      all_aboard: "16:30",
    })
    const rows = await walksFor(day.id)
    assert.equal(rows.length, 1)
    await assert.rejects(
      () =>
        admin.collection("walks").create({
          subject_collection: "days",
          subject_id: day.id,
          subject_key: `days:portugal/madeira-${stamp}-x`,
          role: "ashore",
          trip: trip.id,
          status: "requested",
          created_by: trip.created_by,
        }),
      (e) => {
        assert.ok(errStatus(e) >= 400, errText(e))
        return true
      }
    )
    await assert.rejects(
      () => admin.collection("walks").update(rows[0].id, { scope: otherScope.id }),
      (e) => {
        assert.ok(errStatus(e) >= 400, errText(e))
        return true
      }
    )
    const after = await admin.collection("walks").getOne(rows[0].id)
    assert.equal(after.scope, scope.id)
  })

  it("a walk row whose subject day sits in another scope is refused (error)", async () => {
    const day = await createDay(admin, {
      scope: otherScope.id,
      created_by: otherTrip.created_by,
      trip: otherTrip.id,
      date: "2026-10-07",
      kind: "port",
      place_name: `Gibraltar ${stamp}`,
      country: "UK territory",
      all_aboard: "16:30",
    })
    assert.equal(day.scope, otherScope.id, "the day did not land in the other scope")
    await assert.rejects(
      () =>
        admin.collection("walks").create({
          subject_collection: "days",
          subject_id: day.id,
          subject_key: `days:uk-territory/gibraltar-${stamp}-x`,
          role: "ashore",
          trip: trip.id,
          status: "requested",
          scope: scope.id,
          created_by: trip.created_by,
        }),
      (e) => {
        assert.match(errText(e), /scope must match subject scope/)
        return true
      }
    )
  })
})
