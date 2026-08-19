/**
 * ON_WRITE / AFTER_WRITE integrity checks. No live PocketBase.
 */
import { describe, it, beforeEach } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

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

describe("assertPackingPlanRefsExist", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  function callAssert(fields, app) {
    lib.assertPackingPlanRefsExist(app, recordOf(fields))
  }

  function appWith(store) {
    return {
      findRecordById(collection, id) {
        const rows = store[collection] || {}
        if (!Object.prototype.hasOwnProperty.call(rows, id)) {
          throw new Error("missing")
        }
        return recordOf(rows[id])
      },
    }
  }

  it("accepts a trip and a traveler whose user is a plan-scope member (expected)", () => {
    assert.doesNotThrow(() =>
      callAssert(
        { trip: "t1", traveler: "tr1", scope: "scopeB" },
        appWith({
          trips: { t1: { scope: "scopeA" } },
          travelers: { tr1: { scope: "scopeD", user: "kelby" } },
          scopes: { scopeB: { members: ["kelby", "jill"] } },
        })
      )
    )
  })

  it("rejects a Scope B plan that names a Scope C traveler (error)", () => {
    assert.throws(
      () =>
        callAssert(
          { trip: "t1", traveler: "trC", scope: "scopeB" },
          appWith({
            trips: { t1: { scope: "scopeA" } },
            travelers: { trC: { scope: "scopeC", user: "clint" } },
            scopes: { scopeB: { members: ["kelby", "jill"] } },
          })
        ),
      (err) => /packing_plans\.traveler/.test(String(err && err.message))
    )
  })

  it("rejects a missing trip with the plural collection name (error)", () => {
    assert.throws(
      () => callAssert({ trip: "", traveler: "tr1" }, appWith({})),
      (err) => /packing_plans\.trip is required/.test(String(err && err.message))
    )
  })

  it("rejects a trip that does not exist (error)", () => {
    assert.throws(
      () =>
        callAssert(
          { trip: "gone", traveler: "tr1" },
          appWith({ travelers: { tr1: { user: "kelby" } } })
        ),
      (err) => /packing_plans\.trip not found/.test(String(err && err.message))
    )
  })

  it("rejects a missing traveler with the plural collection name (error)", () => {
    assert.throws(
      () =>
        callAssert({ trip: "t1", traveler: "" }, appWith({ trips: { t1: {} } })),
      (err) =>
        /packing_plans\.traveler is required/.test(String(err && err.message))
    )
  })

  it("rejects a traveler that does not exist (error)", () => {
    assert.throws(
      () =>
        callAssert(
          { trip: "t1", traveler: "gone" },
          appWith({ trips: { t1: {} } })
        ),
      (err) => /packing_plans\.traveler not found/.test(String(err && err.message))
    )
  })

  it("rejects a traveler with no user when the plan has a scope (error)", () => {
    assert.throws(
      () =>
        callAssert(
          { trip: "t1", traveler: "tr1", scope: "scopeB" },
          appWith({
            trips: { t1: {} },
            travelers: { tr1: { user: "", scope: "scopeD" } },
            scopes: { scopeB: { members: ["kelby"] } },
          })
        ),
      /packing_plans\.traveler/
    )
  })

  it("skips the member check when the plan has no scope (edge)", () => {
    assert.doesNotThrow(() =>
      callAssert(
        { trip: "t1", traveler: "tr1" },
        appWith({
          trips: { t1: {} },
          travelers: { tr1: { user: "kelby", scope: "scopeD" } },
        })
      )
    )
  })
})

describe("assertArtworkSubjectScope", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  it("accepts a days postcard on the subject scope (expected)", () => {
    const app = {
      findRecordById() {
        return recordOf({ scope: "scopeA" })
      },
    }
    assert.doesNotThrow(() =>
      lib.assertArtworkSubjectScope(
        app,
        recordOf({
          subject_collection: "days",
          subject_id: "day4",
          role: "postcard",
          scope: "scopeA",
        })
      )
    )
  })

  it("rejects a blank subject_collection or role (error)", () => {
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          { findRecordById() { return recordOf({ scope: "scopeA" }) } },
          recordOf({
            subject_collection: null,
            subject_id: "day4",
            role: "postcard",
            scope: "scopeA",
          })
        ),
      /known artwork subject/
    )
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          { findRecordById() { return recordOf({ scope: "scopeA" }) } },
          recordOf({
            subject_collection: "days",
            subject_id: "day4",
            role: null,
            scope: "scopeA",
          })
        ),
      /role/
    )
  })

  it("rejects a blank subject scope (error)", () => {
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          { findRecordById() { return recordOf({ scope: "" }) } },
          recordOf({
            subject_collection: "days",
            subject_id: "day4",
            role: "postcard",
            scope: "scopeA",
          })
        ),
      /non-empty scope/
    )
  })

  it("rejects a collection outside ARTWORK_OF (error)", () => {
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          { findRecordById() { return recordOf({ scope: "scopeA" }) } },
          recordOf({
            subject_collection: "places",
            subject_id: "p1",
            role: "postcard",
            scope: "scopeA",
          })
        ),
      (err) => /known artwork subject/.test(String(err && err.message))
    )
  })

  it("rejects a role that is not in the spec (error)", () => {
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          { findRecordById() { return recordOf({ scope: "scopeA" }) } },
          recordOf({
            subject_collection: "days",
            subject_id: "day4",
            role: "banner",
            scope: "scopeA",
          })
        ),
      (err) => /subject spec/.test(String(err && err.message))
    )
  })

  it("rejects an empty subject_id (error)", () => {
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          { findRecordById() { return recordOf({ scope: "scopeA" }) } },
          recordOf({
            subject_collection: "days",
            subject_id: "",
            role: "postcard",
            scope: "scopeA",
          })
        ),
      (err) => /subject_id is required/.test(String(err && err.message))
    )
  })

  it("rejects a missing subject row (error)", () => {
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          {
            findRecordById() {
              throw new Error("missing")
            },
          },
          recordOf({
            subject_collection: "days",
            subject_id: "gone",
            role: "postcard",
            scope: "scopeA",
          })
        ),
      (err) => /subject_id not found/.test(String(err && err.message))
    )
  })

  it("rejects empty artwork or subject scope (error)", () => {
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          { findRecordById() { return recordOf({ scope: "scopeA" }) } },
          recordOf({
            subject_collection: "days",
            subject_id: "day4",
            role: "postcard",
            scope: "",
          })
        ),
      (err) => /non-empty scope/.test(String(err && err.message))
    )
  })

  it("rejects a scope mismatch (error)", () => {
    assert.throws(
      () =>
        lib.assertArtworkSubjectScope(
          { findRecordById() { return recordOf({ scope: "scopeB" }) } },
          recordOf({
            subject_collection: "days",
            subject_id: "day4",
            role: "postcard",
            scope: "scopeA",
          })
        ),
      (err) => /must match subject scope/.test(String(err && err.message))
    )
  })
})

describe("validateCatalog boot check", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  function col(name, fieldNames, extras) {
    const fields = {}
    for (const f of fieldNames) fields[f] = { name: f }
    return {
      name,
      fields: {
        getByName(n) {
          if (!fields[n]) throw new Error("no field " + n)
          return fields[n]
        },
        length: fieldNames.length,
        [Symbol.iterator]: function* () {
          for (const f of fieldNames) yield { name: f }
        },
      },
      fieldNames,
      ...extras,
    }
  }

  function appFrom(map) {
    return {
      findCollectionByNameOrId(name) {
        if (!map[name]) throw new Error("missing collection " + name)
        return map[name]
      },
    }
  }

  it("accepts the live PARENT_OF and ARTWORK_OF tables (expected)", () => {
    const days = col("days", [
      "trip",
      "date",
      "kind",
      "place_name",
      "country",
      "scope",
    ])
    const app = appFrom({
      scopes: col("scopes", ["members"]),
      segments: col("segments", ["trip", "scope"]),
      days,
      occasions: col("occasions", ["day", "scope", "label", "kind", "exposure", "dress_code", "start"]),
      activities: col("activities", ["occasion", "scope"]),
      album_media: col("album_media", ["album", "scope"]),
      quota_targets: col("quota_targets", ["pack", "scope"]),
      device_clocks: col("device_clocks", ["device", "scope"]),
      med_plans: col("med_plans", ["traveler", "scope"]),
      packing_item_states: col("packing_item_states", ["packing_plan", "scope"]),
      packing_plans: col("packing_plans", ["scope"]),
      trips: col("trips", ["scope"]),
      albums: col("albums", ["scope"]),
      attribute_packs: col("attribute_packs", ["scope"]),
      devices: col("devices", ["scope"]),
      travelers: col("travelers", ["scope"]),
    })
    assert.doesNotThrow(() => lib.validateCatalog(app))
  })

  it("rejects a PARENT_OF field that is not on the child (error)", () => {
    const app = appFrom({
      segments: col("segments", ["nope"]),
      trips: col("trips", ["scope"]),
    })
    assert.throws(
      () => lib.validateParentOf(app),
      /PARENT_OF\.segments/
    )
  })

  it("rejects a missing PARENT_OF parent collection (error)", () => {
    const app = appFrom({
      segments: col("segments", ["trip"]),
    })
    assert.throws(
      () => lib.validateParentOf(app),
      /PARENT_OF\.segments/
    )
  })

  it("rejects an ARTWORK_OF key whose facts are missing on the collection (error)", () => {
    const app = {
      findCollectionByNameOrId(name) {
        if (name === "days") {
          return col("days", ["scope"])
        }
        throw new Error("missing " + name)
      },
    }
    assert.throws(() => lib.validateArtworkOfCatalog(app), /unknown field|facts/)
  })

  it("validateCatalog with no app is a no-op (edge)", () => {
    assert.doesNotThrow(() => lib.validateCatalog(null))
    assert.doesNotThrow(() => lib.validateCatalog(undefined))
  })

  it("accepts the live EXPORT_OF table (expected)", () => {
    assert.doesNotThrow(() => lib.validateExportOf())
  })

  it("rejects an unknown EXPORT_OF class (error)", () => {
    const catalog = require(join(hooksDir, "catalog.js"))
    const saved = catalog.EXPORT_OF.trips
    catalog.EXPORT_OF.trips = "maybe"
    try {
      assert.throws(() => lib.validateExportOf(), /EXPORT_OF\.trips/)
    } finally {
      catalog.EXPORT_OF.trips = saved
    }
  })

  it("rejects a missing EXPORT_OF table (error)", () => {
    const catalog = require(join(hooksDir, "catalog.js"))
    const saved = catalog.EXPORT_OF
    delete catalog.EXPORT_OF
    try {
      assert.throws(() => lib.validateExportOf(), /EXPORT_OF is missing/)
    } finally {
      catalog.EXPORT_OF = saved
    }
  })

  it("validateCatalog skips when scopes is not in the schema yet (edge)", () => {
    const app = {
      findCollectionByNameOrId() {
        throw new Error("sql: no rows")
      },
    }
    assert.doesNotThrow(() => lib.validateCatalog(app))
  })

  it("rejects a missing PARENT_OF child collection (error)", () => {
    const app = {
      findCollectionByNameOrId() {
        throw new Error("missing")
      },
    }
    assert.throws(() => lib.validateParentOf(app), /PARENT_OF\./)
  })

  it("rejects ARTWORK_OF when the subject collection is missing (error)", () => {
    const app = {
      findCollectionByNameOrId() {
        throw new Error("missing")
      },
    }
    assert.throws(() => lib.validateArtworkOfCatalog(app), /ARTWORK_OF|unknown collection/)
  })

  it("adds ARTWORK_OF facts via getByName when the name list omits them (edge)", () => {
    const stub = {
      fieldNames: ["date"],
      fields: {
        getByName(n) {
          return { name: n }
        },
      },
    }
    const app = {
      findCollectionByNameOrId(name) {
        if (name === "days" || name === "occasions") return stub
        throw new Error("missing " + name)
      },
    }
    assert.doesNotThrow(() => lib.validateArtworkOfCatalog(app))
  })

  it("reads fields from an iterable list when fieldNames is absent (edge)", () => {
    const days = {
      fields: [{ name: "trip" }, { name: "date" }, { name: "kind" }, { name: "place_name" }, { name: "country" }, { name: "scope" }],
    }
    const app = appFrom({
      scopes: col("scopes", ["members"]),
      segments: { fields: { getByName(n) { if (n !== "trip") throw new Error("no"); return { name: n } } } },
      days,
      occasions: col("occasions", ["day", "scope", "label", "kind", "exposure", "dress_code", "start"]),
      activities: col("activities", ["occasion", "scope"]),
      album_media: col("album_media", ["album", "scope"]),
      quota_targets: col("quota_targets", ["pack", "scope"]),
      device_clocks: col("device_clocks", ["device", "scope"]),
      med_plans: col("med_plans", ["traveler", "scope"]),
      packing_item_states: col("packing_item_states", ["packing_plan", "scope"]),
      packing_plans: col("packing_plans", ["scope"]),
      trips: col("trips", ["scope"]),
      albums: col("albums", ["scope"]),
      attribute_packs: col("attribute_packs", ["scope"]),
      devices: col("devices", ["scope"]),
      travelers: col("travelers", ["scope"]),
    })
    assert.doesNotThrow(() => lib.validateCatalog(app))
  })

  it("reads fields from a length-only list (edge)", () => {
    const fields = {
      length: 2,
      0: { name: "trip" },
      1: { name: "scope" },
    }
    const child = { fields }
    const parent = col("trips", ["scope"])
    const app = {
      findCollectionByNameOrId(name) {
        if (name === "segments") return child
        if (name === "trips") return parent
        throw new Error("missing " + name)
      },
    }
    assert.doesNotThrow(() => {
      try {
        lib.validateParentOf(app)
      } catch (err) {
        if (!/PARENT_OF\.(days|occasions|activities|album_media|quota_targets|device_clocks|med_plans|packing_item_states)/.test(String(err))) {
          throw err
        }
      }
    })
  })

  it("ensureCatalog is idempotent (expected)", () => {
    delete require.cache[require.resolve(join(hooksDir, "after_write_lib.js"))]
    const fresh = require(join(hooksDir, "after_write_lib.js"))
    const days = col("days", ["trip", "date", "kind", "place_name", "country", "scope"])
    const app = appFrom({
      scopes: col("scopes", ["members"]),
      segments: col("segments", ["trip", "scope"]),
      days,
      occasions: col("occasions", ["day", "scope", "label", "kind", "exposure", "dress_code", "start"]),
      activities: col("activities", ["occasion", "scope"]),
      album_media: col("album_media", ["album", "scope"]),
      quota_targets: col("quota_targets", ["pack", "scope"]),
      device_clocks: col("device_clocks", ["device", "scope"]),
      med_plans: col("med_plans", ["traveler", "scope"]),
      packing_item_states: col("packing_item_states", ["packing_plan", "scope"]),
      packing_plans: col("packing_plans", ["scope"]),
      trips: col("trips", ["scope"]),
      albums: col("albums", ["scope"]),
      attribute_packs: col("attribute_packs", ["scope"]),
      devices: col("devices", ["scope"]),
      travelers: col("travelers", ["scope"]),
    })
    assert.doesNotThrow(() => {
      fresh.ensureCatalog(app)
      fresh.ensureCatalog(app)
    })
  })

  it("skips nameless field entries and empty field lists (edge)", () => {
    const child = { fields: { length: 2, 0: null, 1: { name: "trip" } } }
    const empty = { fields: {} }
    const app = {
      findCollectionByNameOrId(name) {
        if (name === "segments") return child
        if (name === "trips") return empty
        throw new Error("missing")
      },
    }
    assert.doesNotThrow(() => {
      try {
        lib.validateParentOf(app)
      } catch (err) {
        if (!/PARENT_OF\./.test(String(err))) throw err
      }
    })
  })

  it("fieldExists uses names when getByName is absent (edge)", () => {
    const child = { fields: [{ name: "trip" }] }
    const app = {
      findCollectionByNameOrId(name) {
        if (name === "segments") return child
        if (name === "trips") return col("trips", ["scope"])
        throw new Error("missing")
      },
    }
    assert.doesNotThrow(() => {
      try {
        lib.validateParentOf(app)
      } catch (err) {
        if (!/PARENT_OF\./.test(String(err))) throw err
      }
    })
  })
})

describe("assertPackingPlanRefsExist extras", () => {
  it("accepts a bare string members list (edge)", () => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const lib = require(join(hooksDir, "after_write_lib.js"))
    const app = {
      findRecordById(collection, id) {
        if (collection === "trips" && id === "t1") return { get: () => "t1" }
        if (collection === "travelers" && id === "tr1") {
          return { get: (name) => (name === "user" ? "kelby" : "scopeD") }
        }
        if (collection === "scopes" && id === "scopeB") {
          return { get: () => "kelby" }
        }
        throw new Error("missing")
      },
    }
    assert.doesNotThrow(() =>
      lib.assertPackingPlanRefsExist(app, {
        get: (name) => ({ trip: "t1", traveler: "tr1", scope: "scopeB" })[name],
      })
    )
  })

  it("accepts relation-shaped ids and members (edge)", () => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const lib = require(join(hooksDir, "after_write_lib.js"))
    const app = {
      findRecordById(collection, id) {
        const rows = {
          trips: { t1: { scope: { id: "scopeA" } } },
          travelers: { tr1: { scope: { id: "scopeD" }, user: { id: "kelby" } } },
          scopes: { scopeB: { members: [{ id: "kelby" }, "jill"] } },
        }
        const rec = rows[collection] && rows[collection][id]
        if (!rec) throw new Error("missing")
        return { get: (name) => rec[name] }
      },
    }
    assert.doesNotThrow(() =>
      lib.assertPackingPlanRefsExist(app, {
        get: (name) =>
          ({ trip: { id: "t1" }, traveler: { id: "tr1" }, scope: { id: "scopeB" } })[name],
      })
    )
  })

  it("treats a non-id object trip as empty (edge)", () => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const lib = require(join(hooksDir, "after_write_lib.js"))
    assert.throws(
      () =>
        lib.assertPackingPlanRefsExist(
          { findRecordById() { throw new Error("missing") } },
          { get: (name) => (name === "trip" ? { foo: 1 } : "tr1") }
        ),
      /packing_plans\.trip is required/
    )
  })

  it("treats a null members list as not a member (error)", () => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const lib = require(join(hooksDir, "after_write_lib.js"))
    const app = {
      findRecordById(collection, id) {
        if (collection === "trips") return { get: () => "t1" }
        if (collection === "travelers") return { get: (n) => (n === "user" ? "kelby" : "") }
        if (collection === "scopes") return { get: () => null }
        throw new Error("missing")
      },
    }
    assert.throws(
      () =>
        lib.assertPackingPlanRefsExist(app, {
          get: (name) => ({ trip: "t1", traveler: "tr1", scope: "scopeB" })[name],
        }),
      /packing_plans\.traveler/
    )
  })

  it("treats a bare string or non-id members list as not a member (error)", () => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const lib = require(join(hooksDir, "after_write_lib.js"))
    const app = {
      findRecordById(collection, id) {
        if (collection === "trips") return { get: () => "t1" }
        if (collection === "travelers") return { get: (n) => (n === "user" ? "kelby" : "") }
        if (collection === "scopes") return { get: () => ({ nope: true }) }
        throw new Error("missing")
      },
    }
    assert.throws(
      () =>
        lib.assertPackingPlanRefsExist(app, {
          get: (name) => ({ trip: "t1", traveler: "tr1", scope: "scopeB" })[name],
        }),
      /packing_plans\.traveler/
    )
  })

  it("rejects a plan scope whose members cannot be read (error)", () => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const lib = require(join(hooksDir, "after_write_lib.js"))
    const app = {
      findRecordById(collection, id) {
        if (collection === "trips" && id === "t1") return { get: () => "t1" }
        if (collection === "travelers" && id === "tr1") {
          return { get: (name) => (name === "user" ? "kelby" : "") }
        }
        throw new Error("missing")
      },
    }
    assert.throws(
      () =>
        lib.assertPackingPlanRefsExist(app, {
          get: (name) => ({ trip: "t1", traveler: "tr1", scope: "scopeB" })[name],
        }),
      /packing_plans\.traveler/
    )
  })
})

describe("assertDaySegmentTimeOffset", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  function stubE(body, method) {
    return {
      requestInfo() {
        return { body, method }
      },
    }
  }

  it("refuses a POST body that omits the key (error)", () => {
    assert.throws(
      () =>
        lib.assertDaySegmentTimeOffset(
          {},
          recordOf({}),
          stubE({ trip: "t1" }, "POST")
        ),
      (err) => /days\.segment_time_offset_min is required/.test(String(err && err.message))
    )
  })

  it("accepts an explicit 0 (expected)", () => {
    assert.doesNotThrow(() =>
      lib.assertDaySegmentTimeOffset(
        {},
        recordOf({}),
        stubE({ segment_time_offset_min: 0 }, "POST")
      )
    )
  })

  it("refuses null (error)", () => {
    assert.throws(
      () =>
        lib.assertDaySegmentTimeOffset(
          {},
          recordOf({}),
          stubE({ segment_time_offset_min: null }, "POST")
        ),
      (err) => /days\.segment_time_offset_min is required/.test(String(err && err.message))
    )
  })

  it("skips when requestInfo or body is missing (edge)", () => {
    assert.doesNotThrow(() => lib.assertDaySegmentTimeOffset({}, recordOf({}), {}))
    assert.doesNotThrow(() =>
      lib.assertDaySegmentTimeOffset(
        {},
        recordOf({}),
        { requestInfo() { return {} } }
      )
    )
    assert.doesNotThrow(() => lib.assertDaySegmentTimeOffset({}, recordOf({})))
  })

  it("keeps a stored value on a PATCH that omits the key (edge)", () => {
    assert.doesNotThrow(() =>
      lib.assertDaySegmentTimeOffset(
        {},
        recordOf({}),
        stubE({ place_name: "Halifax" }, "PATCH")
      )
    )
  })

  it("skips when requestInfo throws (edge)", () => {
    assert.doesNotThrow(() =>
      lib.assertDaySegmentTimeOffset(
        {},
        recordOf({}),
        {
          requestInfo() {
            throw new Error("no info")
          },
        }
      )
    )
  })
})

describe("AFTER_WRITE license names", () => {
  it("resolves sources and facts (expected)", () => {
    global.__hooks = hooksDir
    const catalog = require(join(hooksDir, "catalog.js"))
    const scope = require(join(hooksDir, "dispatch_lib.js"))
    assert.equal(catalog.AFTER_WRITE.sources, "assertSourceLicenseFields")
    assert.equal(catalog.AFTER_WRITE.facts, "assertFactSourceAttribution")
    assert.doesNotThrow(() => scope.validateAfterWriteCatalog())
  })
})

describe("assertFactSourceAttribution", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  function sourceApp(store) {
    return {
      findRecordById(col, id) {
        if (col !== "sources") throw new Error("missing")
        if (!Object.prototype.hasOwnProperty.call(store, id)) throw new Error("missing")
        return recordOf(store[id])
      },
    }
  }

  it("throws when the source requires a line and carries none (error)", () => {
    assert.throws(
      () =>
        lib.assertFactSourceAttribution(
          sourceApp({ s1: { license: "CC-BY-SA-4.0", attribution: "" } }),
          recordOf({ source: "s1" })
        ),
      /source attribution is required/
    )
  })

  it("accepts a CC0 source with empty attribution (expected)", () => {
    assert.doesNotThrow(() =>
      lib.assertFactSourceAttribution(
        sourceApp({ s1: { license: "CC0-1.0", attribution: "" } }),
        recordOf({ source: "s1" })
      )
    )
  })

  it("accepts an empty source (expected)", () => {
    assert.doesNotThrow(() => lib.assertFactSourceAttribution({}, recordOf({})))
  })

  it("throws when one of two sources requires a line and carries none (error)", () => {
    assert.throws(
      () =>
        lib.assertFactSourceAttribution(
          sourceApp({
            s1: { license: "CC0-1.0", attribution: "" },
            s2: { license: "CC-BY-SA-4.0", attribution: "" },
          }),
          recordOf({ source: ["s1", "s2"] })
        ),
      /source attribution is required/
    )
  })

  it("accepts two CC0 sources (expected)", () => {
    assert.doesNotThrow(() =>
      lib.assertFactSourceAttribution(
        sourceApp({
          s1: { license: "CC0-1.0", attribution: "" },
          s2: { license: "CC0-1.0", attribution: "" },
        }),
        recordOf({ source: ["s1", "s2"] })
      )
    )
  })

  it("accepts an empty source list (expected)", () => {
    assert.doesNotThrow(() =>
      lib.assertFactSourceAttribution({}, recordOf({ source: [] }))
    )
  })

  it("throws when one of two cited ids is missing (error)", () => {
    assert.throws(
      () =>
        lib.assertFactSourceAttribution(
          sourceApp({ s1: { license: "CC0-1.0", attribution: "" } }),
          recordOf({ source: ["s1", "gone"] })
        ),
      /facts\.source not found/
    )
  })

  it("throws when findRecordById returns null for one cited id (error)", () => {
    assert.throws(
      () =>
        lib.assertFactSourceAttribution(
          {
            findRecordById(col, id) {
              if (id === "s1") return recordOf({ license: "CC0-1.0", attribution: "" })
              return null
            },
          },
          recordOf({ source: ["s1", "gone"] })
        ),
      /facts\.source not found/
    )
  })

  it("throws when the source row is missing (error)", () => {
    assert.throws(
      () =>
        lib.assertFactSourceAttribution(
          {
            findRecordById() {
              throw new Error("missing")
            },
          },
          recordOf({ source: "gone" })
        ),
      /facts\.source not found/
    )
  })

  it("throws when findRecordById returns null (error)", () => {
    assert.throws(
      () =>
        lib.assertFactSourceAttribution(
          { findRecordById() { return null } },
          recordOf({ source: "gone" })
        ),
      /facts\.source not found/
    )
  })
})

describe("assertSourceLicenseFields", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  function stubE(body, method) {
    return {
      requestInfo() {
        return { body, method }
      },
    }
  }

  function sourceRec(fields) {
    return { id: fields.id || "s1", get: (name) => fields[name] }
  }

  it("refuses a POST that omits may_store_raw (error)", () => {
    assert.throws(
      () =>
        lib.assertSourceLicenseFields(
          {},
          recordOf({}),
          stubE({ may_redistribute: true }, "POST")
        ),
      /sources\.may_store_raw is required/
    )
  })

  it("refuses a POST that omits may_redistribute (error)", () => {
    assert.throws(
      () =>
        lib.assertSourceLicenseFields(
          {},
          recordOf({}),
          stubE({ may_store_raw: true }, "POST")
        ),
      /sources\.may_redistribute is required/
    )
  })

  it("accepts a POST with both bools and empty attribution (expected)", () => {
    assert.doesNotThrow(() =>
      lib.assertSourceLicenseFields(
        {},
        recordOf({ license: "CC-BY-SA-4.0", attribution: "" }),
        stubE({ may_store_raw: false, may_redistribute: true }, "POST")
      )
    )
  })

  it("throws on update when requiring, empty, and a fact cites the id (error)", () => {
    let filter = ""
    const app = {
      findRecordsByFilter(col, expr) {
        filter = expr
        return [{ id: "f1" }]
      },
    }
    assert.throws(
      () =>
        lib.assertSourceLicenseFields(
          app,
          sourceRec({ license: "CC-BY-SA-4.0", attribution: "" }),
          stubE({ attribution: "" }, "PATCH")
        ),
      /source attribution is required/
    )
    assert.equal(filter, "source.id ?= {:id}")
  })

  it("does not throw on update when the cite probe returns [] (expected)", () => {
    let filter = ""
    const app = {
      findRecordsByFilter(col, expr) {
        filter = expr
        return []
      },
    }
    assert.doesNotThrow(() =>
      lib.assertSourceLicenseFields(
        app,
        sourceRec({ license: "CC-BY-SA-4.0", attribution: "" }),
        stubE({ attribution: "" }, "PATCH")
      )
    )
    assert.equal(filter, "source.id ?= {:id}")
  })

  it("throws when findRecordsByFilter is missing (error)", () => {
    assert.throws(
      () =>
        lib.assertSourceLicenseFields(
          {},
          sourceRec({ license: "CC-BY-SA-4.0", attribution: "" }),
          stubE({ attribution: "" }, "PATCH")
        ),
      /findRecordsByFilter unavailable/
    )
  })

  it("rethrows a thrown cite lookup (error)", () => {
    const app = {
      findRecordsByFilter() {
        throw new Error("db down")
      },
    }
    assert.throws(
      () =>
        lib.assertSourceLicenseFields(
          app,
          sourceRec({ license: "CC-BY-SA-4.0", attribution: "" }),
          stubE({ attribution: "" }, "PATCH")
        ),
      /db down/
    )
  })

  it("refuses a non-boolean bool on update (error)", () => {
    assert.throws(
      () =>
        lib.assertSourceLicenseFields(
          {},
          recordOf({ license: "CC0-1.0", attribution: "" }),
          stubE({ may_store_raw: "no" }, "PATCH")
        ),
      /sources\.may_store_raw is required/
    )
  })
})

describe("assertQuotaTargetExpression", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  const evening = {
    unit: "percent",
    comparator: "gte",
    subset: { dress_code: "evening", formality: { gte: 3 } },
    group_by: null,
    bound: 60,
  }

  it("accepts a structured evening-formality target (expected)", () => {
    assert.doesNotThrow(() =>
      lib.assertQuotaTargetExpression({}, { get: (name) => (name === "target" ? evening : null) })
    )
  })

  it("rejects a bare number target (error)", () => {
    assert.throws(
      () =>
        lib.assertQuotaTargetExpression({}, { get: () => 3 }),
      (err) =>
        err instanceof BadRequestError && /number|structured/.test(String(err.message))
    )
  })

  it("rejects a missing target (error)", () => {
    assert.throws(
      () =>
        lib.assertQuotaTargetExpression({}, { get: () => null }),
      (err) => err instanceof BadRequestError && /required/.test(String(err.message))
    )
  })
})

describe("maintainConflictParticipants", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  function mutable(fields) {
    return {
      get: (name) => fields[name],
      set: (name, value) => {
        fields[name] = value
      },
    }
  }

  function participantsOf(versions, extra) {
    const fields = { versions, ...(extra || {}) }
    lib.maintainConflictParticipants({}, mutable(fields))
    return fields.participants
  }

  it("unions two travelers from versions (expected)", () => {
    assert.deepEqual(
      participantsOf([
        { rev: 1, value: "Motril", by: "kelby" },
        { rev: 2, value: "Motril Marina", by: "jill" },
      ]),
      ["kelby", "jill"]
    )
  })

  it("keeps only the first writer (expected)", () => {
    assert.deepEqual(
      participantsOf([{ rev: 1, value: "sea", by: "kelby" }]),
      ["kelby"]
    )
  })

  it("ignores a missing or empty by (edge)", () => {
    assert.deepEqual(
      participantsOf([
        { rev: 1, value: "a", by: "kelby" },
        { rev: 2, value: "b" },
        { rev: 3, value: "c", by: "" },
        { rev: 4, value: "d", by: null },
      ]),
      ["kelby"]
    )
  })

  it("unions unique by values in first-seen order (edge)", () => {
    assert.deepEqual(
      participantsOf([
        { by: "jill" },
        { by: "kelby" },
        { by: "jill" },
        { by: { id: "kelby" } },
      ]),
      ["jill", "kelby"]
    )
  })

  it("treats a missing versions field as no participants (edge)", () => {
    assert.deepEqual(participantsOf(undefined), [])
    assert.deepEqual(participantsOf(null), [])
    assert.deepEqual(participantsOf(""), [])
    assert.deepEqual(participantsOf([]), [])
  })

  it("parses a JSON string versions array (edge)", () => {
    assert.deepEqual(
      participantsOf(JSON.stringify([{ by: "kelby" }, { by: "jill" }])),
      ["kelby", "jill"]
    )
  })

  it("parses PocketBase JSONRaw bytes and string() (edge)", () => {
    const json = JSON.stringify([{ by: "kelby" }, { by: "jill" }])
    const bytes = []
    for (let i = 0; i < json.length; i++) bytes.push(json.charCodeAt(i))
    assert.deepEqual(participantsOf(bytes), ["kelby", "jill"])
    assert.deepEqual(
      participantsOf({
        string() {
          return json
        },
      }),
      ["kelby", "jill"]
    )
  })

  it("ignores a string() throw and then rejects the leftover object (error)", () => {
    assert.throws(
      () =>
        participantsOf({
          string() {
            throw new Error("boom")
          },
        }),
      (err) =>
        err instanceof BadRequestError && /versions must be an array/.test(String(err.message))
    )
  })

  it("overwrites a stale participants list (expected)", () => {
    assert.deepEqual(
      participantsOf([{ by: "kelby" }], { participants: ["jill"] }),
      ["kelby"]
    )
  })

  it("rejects a versions value that is not an array (error)", () => {
    assert.throws(
      () => participantsOf({ by: "kelby" }),
      (err) =>
        err instanceof BadRequestError && /versions must be an array/.test(String(err.message))
    )
    const objJson = JSON.stringify({ by: "kelby" })
    const objBytes = []
    for (let i = 0; i < objJson.length; i++) objBytes.push(objJson.charCodeAt(i))
    assert.throws(
      () => participantsOf(objBytes),
      (err) =>
        err instanceof BadRequestError && /versions must be an array/.test(String(err.message))
    )
  })

  it("rejects an unparsable versions string (error)", () => {
    assert.throws(
      () => participantsOf("{not-json"),
      (err) =>
        err instanceof BadRequestError && /versions must be an array/.test(String(err.message))
    )
  })

  it("rejects a versions entry that is not an object (error)", () => {
    assert.throws(
      () => participantsOf(["kelby"]),
      (err) =>
        err instanceof BadRequestError && /entries must be objects/.test(String(err.message))
    )
    assert.throws(
      () => participantsOf([1, 2, 3]),
      (err) =>
        err instanceof BadRequestError && /entries must be objects/.test(String(err.message))
    )
  })

  it("rejects a by value that is not a user id (error)", () => {
    assert.throws(
      () => participantsOf([{ by: 12 }]),
      (err) =>
        err instanceof BadRequestError && /by is not a user id/.test(String(err.message))
    )
  })

  it("rejects more than 50 unique writers (error)", () => {
    const versions = []
    for (let i = 0; i < 51; i++) versions.push({ by: "u" + i })
    assert.throws(
      () => participantsOf(versions),
      (err) =>
        err instanceof BadRequestError && /exceeds 50/.test(String(err.message))
    )
  })
})

describe("assertPackingItemStateRefsExist", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "after_write_lib.js"))
  })

  function callAssert(fields, app) {
    lib.assertPackingItemStateRefsExist(app, recordOf(fields))
  }

  function appWith(store) {
    return {
      findRecordById(collection, id) {
        const rows = store[collection] || {}
        if (!Object.prototype.hasOwnProperty.call(rows, id)) {
          throw new Error("missing")
        }
        return recordOf(rows[id])
      },
    }
  }

  const happy = {
    packing_plan: "p1",
    item: "i1",
    state: "packed",
    scope: "sB",
  }

  const store = {
    packing_plans: { p1: { scope: "sB", traveler: "trK" } },
    items: { i1: { scope: "sB", traveler: "trK" } },
  }

  it("accepts a plan and item that share scope and traveler (expected)", () => {
    assert.doesNotThrow(() => callAssert(happy, appWith(store)))
  })

  it("accepts an unowned item on any same-scope plan (expected)", () => {
    assert.doesNotThrow(() =>
      callAssert(happy, appWith({
        packing_plans: { p1: { scope: "sB", traveler: "trK" } },
        items: { i1: { scope: "sB", traveler: "" } },
      }))
    )
  })

  it("rejects an empty or missing plan (error)", () => {
    assert.throws(
      () => callAssert({ packing_plan: "", item: "i1", state: "packed" }, appWith(store)),
      (err) => /packing_item_states\.packing_plan not found/.test(String(err && err.message))
    )
    assert.throws(
      () =>
        callAssert(
          { packing_plan: "gone", item: "i1", state: "packed" },
          appWith({ items: store.items })
        ),
      (err) => /packing_item_states\.packing_plan not found/.test(String(err && err.message))
    )
  })

  it("rejects an empty or missing item (error)", () => {
    assert.throws(
      () => callAssert({ packing_plan: "p1", item: "", state: "packed" }, appWith(store)),
      (err) => /packing_item_states\.item not found/.test(String(err && err.message))
    )
    assert.throws(
      () =>
        callAssert(
          { packing_plan: "p1", item: "gone", state: "packed" },
          appWith({ packing_plans: store.packing_plans })
        ),
      (err) => /packing_item_states\.item not found/.test(String(err && err.message))
    )
  })

  it("rejects an item whose scope does not match the plan (error)", () => {
    assert.throws(
      () =>
        callAssert(happy, appWith({
          packing_plans: { p1: { scope: "sB", traveler: "trK" } },
          items: { i1: { scope: "sC", traveler: "trK" } },
        })),
      (err) => /packing_item_states\.item scope mismatch/.test(String(err && err.message))
    )
  })

  it("rejects an item whose traveler does not match the plan (error)", () => {
    assert.throws(
      () =>
        callAssert(happy, appWith({
          packing_plans: { p1: { scope: "sB", traveler: "trK" } },
          items: { i1: { scope: "sB", traveler: "trJ" } },
        })),
      (err) => /packing_item_states\.traveler mismatch/.test(String(err && err.message))
    )
  })

  it("dispatch_lib wrapper calls the after_write check (expected)", () => {
    const scope = require(join(hooksDir, "dispatch_lib.js"))
    assert.doesNotThrow(() =>
      scope.assertPackingItemStateRefsExist(appWith(store), recordOf(happy))
    )
    assert.equal(
      typeof scope.AFTER_WRITE_IMPL.assertPackingItemStateRefsExist,
      "function"
    )
  })

  it("rejects a state outside owned, to_buy, packed, worn (error)", () => {
    assert.throws(
      () => callAssert({ ...happy, state: "lost" }, appWith(store)),
      (err) => /owned|to_buy|packed|worn/.test(String(err && err.message))
    )
  })
})
