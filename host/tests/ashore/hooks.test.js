/**
 * Brief 12 PR 2 - the wired half of the ashore window.
 *
 * Three seams, one file, because they are one chain: a column the migration
 * declares, a name the catalog routes, and a body the dispatch engine runs.
 * Break any link and a malformed call time reaches the client as a painted
 * string the parser will silently drop (K5), with no error anywhere.
 *
 *   Seam A  migration 013 -> days schema
 *   Seam B  catalog.AFTER_WRITE -> dispatch.AFTER_WRITE_IMPL (K17)
 *   Seam C  assertDayAshore against fakes
 *   Seam D  the model hook, which is what app.save() reaches (C1/C24), plus
 *           the live 400 over HTTP
 *
 * Seam D is why Brief 12 waited for Phase 1 step 1.1. On the request hook the
 * check would fire for an HTTP write only, and every hook-side app.save() -
 * the seed re-run included - would write an unvalidated day.
 *
 * The schema half is DERIVED by replaying host/pb_migrations (tests/schema), so
 * it fails the moment the migration stops declaring a field, not when someone
 * remembers to update a hand-kept list.
 */
import { describe, it, before, beforeEach } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import vm from "node:vm"

import { deriveCollectionFields } from "../schema/derive_fields.js"
import { assertRowShape } from "../schema/row_shape.js"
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
} from "../support/index.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")
const migrationPath = join(root, "host/pb_migrations/013_day_ashore_window.js")

/** Read at module load: a missing migration must fail loudly, not skip. */
const migrationSrc = readFileSync(migrationPath, "utf8")

/** The same file with comments stripped: prose about `addAt` is not a call. */
const migrationCode = migrationSrc
  .replace(/\/\*[\s\S]*?\*\//g, " ")
  .replace(/^[ \t]*\/\/.*$/gm, " ")

/**
 * The seven columns, in migration order, with the types and constraints the
 * TREE's own convention gives them: `max: 32` like `occasions.start`
 * (002_collections.js:104) and NO `min` on the numbers like
 * `segment_time_offset_min` (002_collections.js:79). A schema `min` would answer a
 * negative duration with PocketBase's message instead of assertDayAshore's,
 * splitting one rule across two enforcers.
 */
const ASHORE_FIELDS = [
  { name: "arrival", type: "text", max: 32 },
  { name: "gangway_open", type: "text", max: 32 },
  { name: "all_aboard", type: "text", max: 32 },
  { name: "tender", type: "bool" },
  { name: "tender_out_min", type: "number" },
  { name: "tender_back_min", type: "number" },
  { name: "gangway_queue_min", type: "number" },
]
const ASHORE_NAMES = ASHORE_FIELDS.map((f) => f.name)

/** What `days` carried before 013. `segment_time_offset_min` is the eighth. */
const PRE_013_DAYS_FIELDS = [
  "id",
  "trip",
  "date",
  "kind",
  "place_name",
  "country",
  "currency",
  "segment_time_offset_min",
  "scope",
  "created_by",
  "created",
  "updated",
]

function fieldCtor(type) {
  return function (spec) {
    return Object.assign({}, spec || {}, { type: (spec && spec.type) || type })
  }
}

/**
 * Load 013 and hand back both halves. `deriveCollectionFields` replays UP only
 * (derive_fields.js:210-214), so DOWN has no other test in the tree.
 */
function loadMigration013() {
  let captured = null
  const sandbox = {
    migrate(up, down) {
      captured = { up, down }
    },
    TextField: fieldCtor("text"),
    NumberField: fieldCtor("number"),
    BoolField: fieldCtor("bool"),
    AutodateField: fieldCtor("autodate"),
  }
  vm.runInContext(migrationSrc, vm.createContext(sandbox), {
    filename: "013_day_ashore_window.js",
  })
  if (!captured) throw new Error("013 never called migrate()")
  return captured
}

/** A `days` collection stand-in that records what the migration did to it. */
function fakeDaysApp(initialNames) {
  const items = (initialNames || []).map((n) => ({ name: n, type: "seeded" }))
  const saves = []
  const resolved = []
  const collection = {
    name: "days",
    fields: {
      add(field) {
        items.push(field)
      },
      removeByName(name) {
        const at = items.findIndex((f) => f.name === name)
        if (at < 0) throw new Error("no field named " + name)
        items.splice(at, 1)
      },
    },
  }
  const app = {
    findCollectionByNameOrId(name) {
      resolved.push(name)
      if (name !== "days") throw new Error("013 resolved '" + name + "'")
      return collection
    },
    save(col) {
      saves.push(col.name)
    },
  }
  return { app, items, saves, resolved }
}

class BadRequestError extends Error {
  constructor(msg) {
    super(msg)
    this.value = msg
    this.name = "BadRequestError"
  }
}

class ForbiddenError extends Error {
  constructor(msg) {
    super(msg)
    this.value = msg
    this.name = "ForbiddenError"
  }
}

function installGlobals() {
  globalThis.__hooks = hooksDir
  globalThis.BadRequestError = BadRequestError
  globalThis.ForbiddenError = ForbiddenError
}

/* ------------------------------------------------------------------ Seam A */

describe("013_day_ashore_window declares the seven call-time columns", () => {
  const { collections, migrationFiles } = deriveCollectionFields()
  const days = collections.get("days")

  it("days carries all seven fields (expected)", () => {
    assert.ok(days, "no migration creates a collection named days")
    for (const name of ASHORE_NAMES) {
      assert.ok(days.includes(name), "days has no " + name + " field")
    }
  })

  it("declares them with the tree's own field convention (expected)", () => {
    const { up } = loadMigration013()
    const fake = fakeDaysApp(PRE_013_DAYS_FIELDS)
    up(fake.app)
    const added = fake.items.slice(PRE_013_DAYS_FIELDS.length)
    assert.deepEqual(
      added.map((f) => f.name),
      ASHORE_NAMES,
      "013 adds a different set, or a different order, than the field table"
    )
    for (let i = 0; i < ASHORE_FIELDS.length; i++) {
      const want = ASHORE_FIELDS[i]
      const got = added[i]
      assert.equal(got.type, want.type, want.name + " has the wrong type")
      assert.equal(got.required, false, want.name + " must be optional (K19)")
      if (want.type === "text") {
        assert.equal(got.max, want.max, want.name + " must match occasions.start")
      } else {
        // A schema `min` would answer a bad duration with PocketBase's message
        // instead of assertDayAshore's, so the error case could not be tested.
        assert.equal("min" in got, false, want.name + " must declare no min")
        assert.equal("max" in got, false, want.name + " must declare no max")
      }
    }
    assert.deepEqual(fake.saves, ["days"], "013 must save days exactly once")
    assert.deepEqual([...new Set(fake.resolved)], ["days"])
  })

  it("keeps every field days already had (edge)", () => {
    for (const kept of PRE_013_DAYS_FIELDS) {
      assert.ok(days.includes(kept), "013 dropped days." + kept)
    }
    // The eighth column. Brief 12 seeds its values (K13); it does not add it.
    assert.doesNotMatch(migrationCode, /segment_time_offset_min/)
    assert.doesNotMatch(migrationCode, /"kind"/)
  })

  it("is the thirteenth migration and adds no collection (edge)", () => {
    assert.ok(
      migrationFiles.includes("013_day_ashore_window.js"),
      "the migration is not in host/pb_migrations"
    )
    assert.doesNotMatch(migrationCode, /new Collection\(/)
    assert.doesNotMatch(migrationCode, /\bdefine\(/)
    // Brief 05 K9 refused days.segment and this brief still does not add it.
    assert.equal(days.includes("segment"), false)
  })

  it("touches days only, by name, with fields.add (error)", () => {
    const resolved = [
      ...migrationCode.matchAll(/findCollectionByNameOrId\("([a-z_]+)"\)/g),
    ].map((m) => m[1])
    assert.deepEqual([...new Set(resolved)], ["days"])
    // A.4: never a generated id. 012's class of defect: never a positional add.
    assert.doesNotMatch(migrationCode, /pbc_/)
    assert.doesNotMatch(migrationCode, /addAt\(/)
    assert.ok(/fields\.add\(/.test(migrationCode))
  })

  it("hand-writes no autodate field and moves no access rule (error)", () => {
    assert.doesNotMatch(migrationCode, /AutodateField/)
    assert.doesNotMatch(migrationCode, /name:\s*"(?:created|updated)"/)
    // K16: no new template, no rule change. days stays T1.
    for (const key of [
      "listRule",
      "viewRule",
      "createRule",
      "updateRule",
      "deleteRule",
    ]) {
      assert.equal(migrationCode.includes(key), false, "013 touches " + key)
    }
  })

  it("lets a days fixture carry the seven, and still refuses queue_min (error)", () => {
    const row = {
      date: "2026-09-28",
      kind: "port",
      arrival: "08:00",
      gangway_open: "08:00",
      all_aboard: "16:30",
      tender: false,
      tender_out_min: 0,
      tender_back_min: 0,
      gangway_queue_min: 0,
    }
    assert.equal(assertRowShape("days", row), row)
    // K10: gangway_queue_min is the only gangway-queue column.
    assert.throws(
      () => assertRowShape("days", { queue_min: 0 }),
      /invents field\(s\) \[queue_min\]/
    )
  })

  it("down() removes exactly the seven (down)", () => {
    const { up, down } = loadMigration013()
    const fake = fakeDaysApp(PRE_013_DAYS_FIELDS)
    up(fake.app)
    down(fake.app)
    assert.deepEqual(
      fake.items.map((f) => f.name),
      PRE_013_DAYS_FIELDS,
      "down() must leave days exactly as 012 left it"
    )
    assert.ok(fake.items.some((f) => f.name === "segment_time_offset_min"))
    assert.deepEqual(fake.saves, ["days", "days"])
  })

  it("down() on a collection that never got the seven does not throw (boundary)", () => {
    const { down } = loadMigration013()
    const fake = fakeDaysApp(PRE_013_DAYS_FIELDS)
    assert.doesNotThrow(() => down(fake.app))
    assert.deepEqual(fake.items.map((f) => f.name), PRE_013_DAYS_FIELDS)
  })
})

/* ------------------------------------------------------------------ Seam B */

describe("assertDayAshore is registered in dispatch, not in the kernel (K17)", () => {
  const catalog = require(join(hooksDir, "catalog.js"))
  const dispatch = require(join(hooksDir, "dispatch/after_write.js"))
  const checks = require(join(hooksDir, "shared/after_write_lib.js"))

  it("the catalog names the check on days (expected)", () => {
    assert.deepEqual(catalog.AFTER_WRITE.days, ["assertDayAshore", "rebuildInTownWindows"])
  })

  it("the dispatch table holds the same function object (expected)", () => {
    assert.equal(
      dispatch.AFTER_WRITE_IMPL.assertDayAshore,
      checks.assertDayAshore,
      "a second wrapper here is a second behaviour to keep in step"
    )
    assert.equal(
      dispatch.resolveAfterWriteCheck("assertDayAshore"),
      checks.assertDayAshore
    )
  })

  it("the whole catalog still resolves, days among its named entries (edge)", () => {
    installGlobals()
    assert.doesNotThrow(() => dispatch.validateAfterWriteCatalog())
    // A silent DROP is what this catches, and a name list says which one went.
    // The list is asserted by name, never by a bare count: a pinned integer
    // fails on somebody else's registration and says nothing about which
    // collection moved. Adding a check here is one line; losing one is a fail.
    assert.deepEqual(Object.keys(catalog.AFTER_WRITE).sort(), [
      "activities",
      "album_media",
      "artworks",
      "captions",
      // Brief 14: the security half of the check-in check.
      "checkins",
      // TDD step 1.9 (gap C42): the T6 rule reads `participants`, so a hook
      // owns the field.
      "conflicts",
      "days",
      "occasions",
      "outfits",
      "packing_plans",
      // TDD step 2b.7 (gap C36): quota_lib is the single author of what a
      // legal target expression is, and this is where that runs.
      "quota_targets",
      // TDD step 1.18 (gap C28): the store-time half of the licence rule.
      // `sources` is UNSCOPED, and it runs only because dispatch/kernel.js asks
      // Plane 2 about every non-system collection rather than the scoped ones.
      "sources",
      "tasks",
      "walks",
    ])
    // Every registered name must resolve to a real body, not just days.
    const names = Object.keys(catalog.AFTER_WRITE)
    assert.ok(names.indexOf("days") >= 0, "days must stay registered")
    for (const collectionName of names) {
      // A collection may register a LIST since TDD step 2.9 (`artworks` needs
      // the scope match and the likeness consent), so the entry is read through
      // checkNamesFor rather than as a bare name.
      for (const name of dispatch.checkNamesFor(catalog.AFTER_WRITE[collectionName])) {
        assert.equal(typeof dispatch.resolveAfterWriteCheck(name), "function")
      }
    }
  })

  it("the Plane 1 kernel never learns the name (error)", () => {
    // K17: scope_lib.js is the access kernel and the churn hotspot gap S3
    // split. A check body or a registration there is the shape Brief 12 refuses.
    const src = readFileSync(join(hooksDir, "shared/scope_lib.js"), "utf8")
    assert.equal(src.includes("assertDayAshore"), false)
    assert.equal(src.includes("ashore_lib"), false)
  })

  it("a typo in the catalog still fails loudly (boundary)", () => {
    assert.throws(
      () => dispatch.resolveAfterWriteCheck("assertDayAshoreTypo"),
      /unknown check 'assertDayAshoreTypo'/
    )
  })
})

/* ------------------------------------------------------------------ Seam C */

describe("assertDayAshore", () => {
  let lib

  beforeEach(() => {
    installGlobals()
    lib = require(join(hooksDir, "shared/after_write_lib.js"))
  })

  /** An app whose every read raises: the check must need no row lookup. */
  function noReadApp() {
    return {
      findRecordById() {
        throw new Error("assertDayAshore must not read another row")
      },
      findRecordsByFilter() {
        throw new Error("assertDayAshore must not query")
      },
    }
  }

  /** Records what the check wrote back, so normalization is observable. */
  function recordOf(fields) {
    const written = {}
    return {
      written,
      get: (name) => (name in written ? written[name] : fields[name]),
      set: (name, value) => {
        written[name] = value
      },
    }
  }

  function call(fields) {
    const record = recordOf(fields)
    lib.assertDayAshore(noReadApp(), record)
    return record.written
  }

  const PORT_DAY = {
    arrival: "08:00",
    gangway_open: "08:00",
    all_aboard: "16:30",
    tender: false,
    tender_out_min: 0,
    tender_back_min: 0,
    gangway_queue_min: 0,
  }

  const SEA_DAY = {
    arrival: "",
    gangway_open: "",
    all_aboard: "",
    tender: false,
    tender_out_min: 0,
    tender_back_min: 0,
    gangway_queue_min: 0,
  }

  it("accepts a well-formed Halifax day (expected)", () => {
    assert.doesNotThrow(() => call(PORT_DAY))
  })

  it("accepts a sea day with every column empty (expected)", () => {
    assert.doesNotThrow(() => call(SEA_DAY))
  })

  it("accepts one bound on its own (edge, K19)", () => {
    assert.doesNotThrow(() =>
      call(Object.assign({}, SEA_DAY, { gangway_open: "08:00" }))
    )
    assert.doesNotThrow(() =>
      call(Object.assign({}, SEA_DAY, { all_aboard: "16:30" }))
    )
  })

  it("accepts a row whose every column reads undefined (edge)", () => {
    assert.doesNotThrow(() => call({}))
  })

  it("accepts an overnight call where all_aboard precedes gangway_open (edge, K18)", () => {
    assert.doesNotThrow(() =>
      call(Object.assign({}, PORT_DAY, { gangway_open: "22:00", all_aboard: "01:00" }))
    )
  })

  it("rejects a clock that is not zero-padded HH:MM (error)", () => {
    assert.throws(
      () => call(Object.assign({}, PORT_DAY, { arrival: "8:00" })),
      (err) =>
        err.name === "BadRequestError" && /days\.arrival must be HH:MM/.test(err.message)
    )
  })

  it("rejects an out-of-range clock (error)", () => {
    assert.throws(
      () => call(Object.assign({}, PORT_DAY, { all_aboard: "24:00" })),
      /days\.all_aboard must be HH:MM/
    )
  })

  it("rejects a negative duration (error)", () => {
    assert.throws(
      () => call(Object.assign({}, PORT_DAY, { tender_out_min: -5 })),
      /days\.tender_out_min must be a number >= 0/
    )
  })

  it("rejects a non-boolean tender (error)", () => {
    assert.throws(
      () => call(Object.assign({}, PORT_DAY, { tender: "yes" })),
      /days\.tender must be a boolean/
    )
  })

  it("reports two malformed columns in one message, in field order (boundary)", () => {
    assert.throws(
      () =>
        call(
          Object.assign({}, PORT_DAY, {
            gangway_queue_min: "abc",
            arrival: "aa:bb",
          })
        ),
      (err) => {
        assert.equal(
          err.message,
          "days.arrival must be HH:MM; days.gangway_queue_min must be a number >= 0"
        )
        return true
      }
    )
  })

  it("stores a clock in canonical form, whitespace and all (expected)", () => {
    // The write is where the value becomes canonical, because validation
    // already trims and the column carries no pattern: without this, " 16:30"
    // is a 200 and " 16:30" is what every reader gets back. The client then
    // disagrees with itself - the diary trims and paints the gangway-close row
    // red, the strict leave-by parse drops the same string and hides the chip.
    assert.deepEqual(call(Object.assign({}, PORT_DAY, { all_aboard: " 16:30" })), {
      all_aboard: "16:30",
    })
    assert.deepEqual(
      call(Object.assign({}, PORT_DAY, { arrival: " 08:00", gangway_open: "08:00 " })),
      { arrival: "08:00", gangway_open: "08:00" }
    )
  })

  it("writes nothing back when every column is already canonical (edge)", () => {
    assert.deepEqual(call(PORT_DAY), {})
    assert.deepEqual(call(SEA_DAY), {})
    assert.deepEqual(call({}), {})
  })

  it("still rejects a padded-but-malformed clock after normalizing (error)", () => {
    // Trimming is not rescuing: " 8:00 " normalizes to "8:00" and stays a 400.
    assert.throws(
      () => call(Object.assign({}, PORT_DAY, { arrival: " 8:00 " })),
      /days\.arrival must be HH:MM/
    )
  })

  it("reads no other row (boundary)", () => {
    // dispatch/after_write.js:7 and after_write_lib.js:13: a model-hook check
    // runs before the row has an id, so it must not need one.
    assert.doesNotThrow(() => call(PORT_DAY))
    assert.throws(
      () => call(Object.assign({}, PORT_DAY, { arrival: "8:00" })),
      /must be HH:MM/
    )
  })
})

/* ------------------------------------------------------------------ Seam D */

const registered = { create: [], update: [], delete: [] }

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
globalThis.onRecordDelete = collect(registered.delete)
globalThis.onRecordCreateRequest = () => {}
globalThis.onRecordUpdateRequest = () => {}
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

/** A model-hook event: no auth, no e.collection - exactly what app.save() gives. */
function modelEvent(type, fields, store) {
  const sets = {}
  const calls = { next: 0 }
  const collection = {
    name: "days",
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
      app: {
        findRecordById(col, id) {
          const rows = (store || {})[col] || {}
          if (!Object.prototype.hasOwnProperty.call(rows, id)) {
            throw new Error("missing " + col + "/" + id)
          }
          const row = rows[id]
          return { id, get: (n) => row[n] }
        },
      },
      record: {
        id: "d1",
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

describe("a days write through app.save() runs assertDayAshore (C1, C24)", () => {
  beforeEach(() => {
    installGlobals()
  })

  // scopes/s1 is here for Phase 1's assertCreateAuthor, which admits the
  // author on the model create path: created_by must be a member of the
  // row's effective scope. Without the scope row that check fails closed on
  // its findRecordById, so every days create in this seam would raise
  // "missing scopes/s1" before assertDayAshore ever ran.
  const store = {
    trips: { t1: { scope: "s1" } },
    days: { d1: { scope: "s1", created_by: "u1" } },
    scopes: { s1: { members: ["u1"] } },
  }

  it("a well-formed day commits (expected)", () => {
    const handlers = handlersFor(registered.create, "days")
    assert.ok(handlers.length > 0, "no model create hook to run the check")
    const ctx = modelEvent(
      "create",
      { id: "d1", trip: "t1", created_by: "u1", date: "2026-09-28", kind: "port", arrival: "08:00", gangway_open: "08:00", all_aboard: "16:30", tender: false, tender_out_min: 0, tender_back_min: 0, gangway_queue_min: 0 },
      store
    )
    for (const h of handlers) h(ctx.e)
    assert.equal(ctx.calls.next, handlers.length)
    assert.equal(ctx.sets.scope, "s1")
  })

  it("a malformed all_aboard is refused on the path a request hook cannot see (error)", () => {
    // THE test Brief 12 waited on Phase 1 step 1.1 for. onRecordCreateRequest
    // never fires for a hook-side app.save(), so a request-level check would
    // let host/tools/seed-escape-timeline.mjs and every pipeline write past it.
    const handlers = handlersFor(registered.create, "days")
    const ctx = modelEvent(
      "create",
      { id: "d1", trip: "t1", created_by: "u1", date: "2026-09-28", kind: "port", all_aboard: "24:00" },
      store
    )
    assert.throws(
      () => {
        for (const h of handlers) h(ctx.e)
      },
      /days\.all_aboard must be HH:MM/
    )
    assert.equal(ctx.calls.next, 0, "a malformed day must not commit")
  })

  it("an update through app.save() is validated too (edge)", () => {
    const handlers = handlersFor(registered.update, "days")
    assert.ok(handlers.length > 0, "no model update hook to run the check")
    const ctx = modelEvent(
      "update",
      { id: "d1", scope: "s1", trip: "t1", created_by: "u1", gangway_open: "8:00" },
      store
    )
    assert.throws(
      () => {
        for (const h of handlers) h(ctx.e)
      },
      /days\.gangway_open must be HH:MM/
    )
    assert.equal(ctx.calls.next, 0)
  })

  it("clearing a bound back to empty is still a legal update (boundary, K19)", () => {
    const handlers = handlersFor(registered.update, "days")
    const ctx = modelEvent(
      "update",
      { id: "d1", scope: "s1", trip: "t1", created_by: "u1", gangway_open: "", all_aboard: "16:30" },
      store
    )
    for (const h of handlers) h(ctx.e)
    assert.equal(ctx.calls.next, handlers.length)
  })
})

describe("live days rows carry the ashore window", { skip: !hasPb }, () => {
  let pb
  let scope
  let owner
  let trip

  before(async () => {
    pb = await authAdmin()
    const stamp = makeStamp()
    owner = await createUser(pb, {
      email: `ashore-${stamp}@tripplanner.test`,
      displayName: "Ashore curator",
    })
    scope = await createScope(pb, {
      label: `ashore-${stamp}`,
      members: [owner.id],
      editors: [owner.id],
      owners: [owner.id],
      enabled_modules: ["timeline"],
    })
    trip = await createTrip(pb, {
      scope: scope.id,
      created_by: owner.id,
      type: "cruise",
      name: `Ashore Escape ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    await pb.collection("scopes").update(scope.id, { trip: trip.id })
  })

  let seq = 0
  const body = (extra) => {
    seq += 1
    return {
      scope: scope.id,
      created_by: owner.id,
      trip: trip.id,
      date: "2026-09-" + String(10 + seq).padStart(2, "0"),
      kind: "port",
      place_name: "Halifax",
      country: "Canada",
      ...extra,
    }
  }

  it("round-trips a well-formed window (expected)", async () => {
    const written = await createDay(
      pb,
      body({
        arrival: "08:00",
        gangway_open: "08:00",
        all_aboard: "16:30",
        tender: false,
        tender_out_min: 0,
        tender_back_min: 0,
        gangway_queue_min: 0,
      })
    )
    const read = await pb.collection("days").getOne(written.id)
    assert.equal(read.arrival, "08:00")
    assert.equal(read.gangway_open, "08:00")
    assert.equal(read.all_aboard, "16:30")
    assert.equal(read.tender, false)
    assert.equal(read.tender_out_min, 0)
    assert.equal(read.tender_back_min, 0)
    assert.equal(read.gangway_queue_min, 0)
  })

  it("comes back empty when the seed omits the seven (edge)", async () => {
    const written = await createDay(pb, body({ kind: "sea", place_name: "Atlantic" }))
    const read = await pb.collection("days").getOne(written.id)
    assert.equal(read.arrival, "")
    assert.equal(read.gangway_open, "")
    assert.equal(read.all_aboard, "")
    assert.equal(read.tender, false)
    assert.equal(read.tender_out_min, 0)
  })

  it("refuses a malformed all_aboard with the check's own message (error)", async () => {
    await assert.rejects(
      () => createDay(pb, body({ all_aboard: "24:00" })),
      (e) => {
        assert.equal(errStatus(e), 400)
        // PocketBase upper-cases the first letter of an API error and appends
        // a period, so the check's "days.all_aboard must be HH:MM" reaches the
        // wire as "Days.all_aboard must be HH:MM." It is still assertDayAshore
        // talking: 013 declares no format constraint, so PocketBase has no
        // message of its own to answer with.
        assert.match(errText(e), /Days\.all_aboard must be HH:MM\./)
        assert.doesNotMatch(errText(e), /invalid|failed to load/i)
        return true
      }
    )
    await assert.rejects(
      () => createDay(pb, body({ tender_back_min: -1 })),
      (e) => errStatus(e) === 400
    )
  })

  it("lets an editor correct one bound and clear the other (boundary)", async () => {
    const written = await createDay(
      pb,
      body({ gangway_open: "08:00", all_aboard: "16:30" })
    )
    const renamed = await pb
      .collection("days")
      .update(written.id, { place_name: "Halifax NS" })
    assert.equal(renamed.all_aboard, "16:30")
    const cleared = await pb.collection("days").update(written.id, { gangway_open: "" })
    assert.equal(cleared.gangway_open, "")
    assert.equal(cleared.all_aboard, "16:30")
  })
})
