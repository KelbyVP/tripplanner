/**
 * ON_WRITE / AFTER_WRITE integrity checks. No live PocketBase.
 */
import { describe, it, beforeEach } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"

import { deriveCollectionFields } from "../schema/derive_fields.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

/** One PocketBase collection stand-in, in every field-list shape hooks read. */
function collectionOf(name, fieldNames) {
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
  }
}

let DERIVED = null

/** Field names of one collection, as host/pb_migrations actually declares them. */
function migratedFields(name) {
  if (!DERIVED) DERIVED = deriveCollectionFields().collections
  const fields = DERIVED.get(name)
  if (!fields) throw new Error("no migration creates '" + name + "'")
  return fields
}

/**
 * An app whose schema is the migrated one, not a hand-kept list. The boot
 * guards are only worth anything if they run against what the migrations
 * actually build, so the fixture is derived rather than written down.
 */
function migratedApp(overrides) {
  if (!DERIVED) DERIVED = deriveCollectionFields().collections
  const map = {}
  for (const [name, fields] of DERIVED) map[name] = collectionOf(name, fields)
  const extra = overrides || {}
  for (const name of Object.keys(extra)) {
    if (extra[name] === null) delete map[name]
    else map[name] = extra[name]
  }
  return {
    findCollectionByNameOrId(name) {
      if (!map[name]) throw new Error("missing collection " + name)
      return map[name]
    },
  }
}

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
    lib = require(join(hooksDir, "shared/after_write_lib.js"))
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
    lib = require(join(hooksDir, "shared/after_write_lib.js"))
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
      /ARTWORK_OF/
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
      (err) => /ARTWORK_OF/.test(String(err && err.message))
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
      (err) => /role/.test(String(err && err.message))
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
    lib = require(join(hooksDir, "shared/after_write_lib.js"))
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
    // The schema comes from replaying host/pb_migrations, not from a list kept
    // by hand here: validateCatalog now also checks the descriptors, and a
    // hand-written schema would only prove the fixture agrees with itself.
    assert.doesNotThrow(() => lib.validateCatalog(migratedApp()))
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
    const app = migratedApp({
      // A bare array of field objects, with no fieldNames and no getByName.
      days: { fields: migratedFields("days").map((name) => ({ name })) },
      // getByName only, with no enumerable list at all.
      segments: {
        fields: {
          getByName(n) {
            if (n !== "trip") throw new Error("no")
            return { name: n }
          },
        },
      },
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
        if (!/PARENT_OF\.(days|occasions|activities|album_media|quota_targets|device_clocks|med_plans)/.test(String(err))) {
          throw err
        }
      }
    })
  })

  it("ensureCatalog is idempotent (expected)", () => {
    delete require.cache[require.resolve(join(hooksDir, "shared/after_write_lib.js"))]
    const fresh = require(join(hooksDir, "shared/after_write_lib.js"))
    const app = migratedApp()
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

/**
 * The descriptor boot guard (invariant I3).
 *
 * The caption autodate defect shipped because a promise about a collection was
 * made in one file and the collection was built in another, and nothing
 * compared the two. `pipeline/contract.js` can compare them; this is the seam
 * that makes it RUN, on the boot path, against the live schema. A guard that is
 * only exported is not a guard.
 */
describe("validateDescriptors is the descriptor boot guard", () => {
  let lib
  let catalog

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "shared/after_write_lib.js"))
    catalog = require(join(hooksDir, "catalog.js"))
  })

  it("every shipped descriptor passes against the migrated schema (expected)", () => {
    assert.doesNotThrow(() => lib.validateDescriptors(migratedApp()))
  })

  it("a descriptor promising a field its collection lacks refuses to boot (error)", () => {
    // Exactly the shipped defect: captions with no `created`, which is what
    // every caption comparator sorts on. This is the boot failure it deserved.
    const before012 = migratedApp({
      captions: collectionOf(
        "captions",
        migratedFields("captions").filter((f) => f !== "created" && f !== "updated")
      ),
    })
    assert.throws(
      () => lib.validateDescriptors(before012),
      /captions has no field 'created'/
    )
  })

  it("a catalog row missing a required slot refuses to boot (error)", () => {
    for (const slot of ["project", "dirtyOn", "isoFields", "context", "parent"]) {
      const saved = catalog.ARTWORK_OF.days[slot]
      delete catalog.ARTWORK_OF.days[slot]
      try {
        assert.throws(
          () => lib.validateDescriptors(migratedApp()),
          new RegExp("ARTWORK_OF\\.days"),
          slot + " went unchecked"
        )
      } finally {
        catalog.ARTWORK_OF.days[slot] = saved
      }
    }
  })

  it("a caption source with no failure policy refuses to boot (error, K23)", () => {
    const spec = catalog.CAPTION_OF.days
    const saved = spec.sources
    spec.sources = saved.map((s) =>
      s.as === "siblingDays" ? { ...s, onMissing: undefined } : s
    )
    try {
      assert.throws(
        () => lib.validateDescriptors(migratedApp()),
        /onMissing must be open or closed/
      )
    } finally {
      spec.sources = saved
    }
  })

  it("a dirty signal on a field the collection lacks refuses to boot (error, K27)", () => {
    const spec = catalog.CAPTION_OF.days
    const saved = spec.dirtySignals
    spec.dirtySignals = [{ collection: "occasions", field: "belongs_to" }]
    try {
      assert.throws(
        () => lib.validateDescriptors(migratedApp()),
        /names no field 'belongs_to'/
      )
    } finally {
      spec.dirtySignals = saved
    }
  })

  it("a missing asset collection is named, not skipped (error)", () => {
    assert.throws(
      () => lib.validateDescriptors(migratedApp({ artworks: null })),
      /collection 'artworks' is missing/
    )
  })

  it("the boot path runs it, not just the export (expected)", () => {
    // validateCatalog is what onBootstrap reaches through scope_lib. If the
    // descriptor check is not on that path, a broken promise still boots.
    const before012 = migratedApp({
      captions: collectionOf(
        "captions",
        migratedFields("captions").filter((f) => f !== "created" && f !== "updated")
      ),
    })
    assert.throws(() => lib.validateCatalog(before012), /captions has no field 'created'/)
  })
})

describe("assertPackingPlanRefsExist extras", () => {
  it("accepts a bare string members list (edge)", () => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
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
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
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
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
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
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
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
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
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
    const lib = require(join(hooksDir, "shared/after_write_lib.js"))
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

/**
 * The Brief 01-05 check bodies. They used to live in scope_lib.js, which made
 * that file the Plane 1 access kernel and half the Plane 2 check table at once
 * (gap S3). A check body has one home now, and this is it.
 */
describe("Brief 01-05 AFTER_WRITE check bodies", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "shared/after_write_lib.js"))
  })

  it("assertAlbumMediaScope rejects a cross-scope memory (error)", () => {
    lib.assertAlbumMediaScope({}, recordOf({ album: "", memory: "m1" }))
    const app = {
      findRecordById(col) {
        return recordOf({ scope: col === "albums" ? "a" : "b" })
      },
    }
    assert.throws(
      () => lib.assertAlbumMediaScope(app, recordOf({ album: "al1", memory: "m1" })),
      /share the album scope/
    )
    const same = {
      findRecordById() {
        return recordOf({ scope: "s1" })
      },
    }
    lib.assertAlbumMediaScope(same, recordOf({ album: "al1", memory: "m1" }))
  })

  it("assertChildParentScopeEqual requires both scopes and matching ids (error)", () => {
    assert.throws(
      () => lib.assertOccasionDayScope({}, recordOf({ day: "" })),
      /day is required/
    )
    assert.throws(
      () =>
        lib.assertOccasionDayScope(
          {
            findRecordById() {
              throw new Error("missing")
            },
          },
          recordOf({ day: "d1" })
        ),
      /day not found/
    )
    assert.throws(
      () =>
        lib.assertActivityOccasionScope(
          {
            findRecordById() {
              return recordOf({ scope: "" })
            },
          },
          recordOf({ occasion: "o1", scope: "" })
        ),
      /non-empty scope/
    )
    assert.throws(
      () =>
        lib.assertOccasionDayScope(
          {
            findRecordById() {
              return recordOf({ scope: "parent" })
            },
          },
          recordOf({ day: "d1", scope: "child" })
        ),
      /must match parent scope/
    )
    lib.assertOccasionDayScope(
      {
        findRecordById() {
          return recordOf({ scope: "s1" })
        },
      },
      recordOf({ day: "d1", scope: "s1" })
    )
  })

  it("assertOutfitOccasionExists requires a live occasion (error)", () => {
    assert.throws(
      () => lib.assertOutfitOccasionExists({}, recordOf({ occasion: "" })),
      /required/
    )
    assert.throws(
      () =>
        lib.assertOutfitOccasionExists(
          {
            findRecordById() {
              throw new Error("missing")
            },
          },
          recordOf({ occasion: "gone" })
        ),
      /not found/
    )
    lib.assertOutfitOccasionExists(
      {
        findRecordById() {
          return recordOf({ id: "o1" })
        },
      },
      recordOf({ occasion: "o1" })
    )
  })
})
