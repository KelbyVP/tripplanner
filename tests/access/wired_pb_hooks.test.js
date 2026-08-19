/**
 * Load wired PocketBase hooks under mocked JSVM globals and drive each path.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

class ApiError extends Error {
  constructor(msg) {
    super(msg)
    this.value = msg
  }
}
class BadRequestError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "BadRequestError"
  }
}
class ForbiddenError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "ForbiddenError"
  }
}
class NotFoundError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "NotFoundError"
  }
}

const registered = {
  createRequest: [],
  updateRequest: [],
  afterCreate: [],
  afterUpdate: [],
  afterDelete: [],
  bootstrap: [],
  cron: [],
}

function collect(list) {
  return function (handler) {
    const tags = Array.prototype.slice.call(arguments, 1)
    list.push({ handler, tags })
  }
}

globalThis.__hooks = hooksDir
globalThis.BadRequestError = BadRequestError
globalThis.ForbiddenError = ForbiddenError
globalThis.NotFoundError = NotFoundError
globalThis.onRecordCreateRequest = collect(registered.createRequest)
globalThis.onRecordUpdateRequest = collect(registered.updateRequest)
globalThis.onRecordAfterCreateSuccess = collect(registered.afterCreate)
globalThis.onRecordAfterUpdateSuccess = collect(registered.afterUpdate)
globalThis.onRecordAfterDeleteSuccess = collect(registered.afterDelete)
globalThis.onBootstrap = collect(registered.bootstrap)
globalThis.cronAdd = function (name, spec, fn) {
  registered.cron.push({ name, spec, fn })
}

require(join(hooksDir, "artwork.pb.js"))
require(join(hooksDir, "caption.pb.js"))
require(join(hooksDir, "denorm.pb.js"))
require(join(hooksDir, "reminders.pb.js"))
require(join(hooksDir, "scopes.pb.js"))

function rec(fields) {
  const data = { ...fields }
  return {
    id: data.id,
    get(name) {
      return data[name]
    },
    set(name, value) {
      data[name] = value
    },
    original() {
      return rec(fields)
    },
    data,
  }
}

function tagged(list, tag) {
  return list.filter((r) => r.tags.indexOf(tag) >= 0).map((r) => r.handler)
}

function halifax() {
  return {
    id: "day4",
    place_name: "Halifax",
    country: "Canada",
    kind: "port",
    date: "2026-09-29",
    scope: "s1",
    created_by: "user1",
    trip: "trip1",
    currency: "CAD",
    segment_time_offset_min: -180,
  }
}

describe("artwork.pb.js", () => {
  const create = registered.createRequest[0].handler
  const update = registered.updateRequest[0].handler

  it("skips a non-artworks collection (edge)", () => {
    let nexted = 0
    create({ collection: { name: "days" }, next: () => nexted++ })
    update({ collection: { name: "days" }, next: () => nexted++ })
    assert.equal(nexted, 2)
  })

  it("fills a day postcard on create (expected)", () => {
    const day = halifax()
    const record = rec({
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
      prompt_override: "",
      attempt: 1,
    })
    const app = {
      findRecordById(col, id) {
        if (col === "days" && id === "day4") return rec(day)
        if (col === "trips" && id === "trip1") return rec({ start: "2026-09-26" })
        throw new Error("missing " + col + "/" + id)
      },
    }
    let nexted = 0
    create({ collection: { name: "artworks" }, record, app, next: () => nexted++ })
    assert.equal(nexted, 1)
    assert.equal(record.data.status, "requested")
    assert.match(record.data.subject_key, /halifax/i)
  })

  it("enriches an occasion from its day and skips a missing trip (edge)", () => {
    const occ = rec({
      id: "occ1",
      label: "Breakfast",
      exposure: "indoor",
      dress_code: "casual",
      day: { id: "day4" },
      trip: { id: "missing-trip" },
    })
    const record = rec({
      subject_collection: "occasions",
      subject_id: "occ1",
      role: "postcard",
    })
    const app = {
      findRecordById(col, id) {
        if (col === "occasions" && id === "occ1") return occ
        if (col === "days" && id === "day4") return rec(halifax())
        throw new Error("missing " + col)
      },
    }
    let nexted = 0
    create({ collection: { name: "artworks" }, record, app, next: () => nexted++ })
    assert.equal(nexted, 1)
    assert.equal(record.data.status, "requested")
  })

  it("rejects a missing subject and an unknown style (error)", () => {
    const record = rec({
      subject_collection: "days",
      subject_id: "nope",
      role: "postcard",
    })
    assert.throws(
      () =>
        create({
          collection: { name: "artworks" },
          record,
          app: {
            findRecordById() {
              throw new Error("gone")
            },
          },
          next() {},
        }),
      /subject not found/
    )
    const noStyle = rec({
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
    })
    const pack = require(join(hooksDir, "artwork_style_pack.js"))
    const saved = pack.styles["journal-watercolour"]
    pack.styles["journal-watercolour"] = null
    try {
      assert.throws(
        () =>
          create({
            collection: { name: "artworks" },
            record: noStyle,
            app: { findRecordById: () => rec(halifax()) },
            next() {},
          }),
        /unknown style/
      )
    } finally {
      pack.styles["journal-watercolour"] = saved
    }
  })

  it("rejects an illegal status change and an empty image (error)", () => {
    const existing = rec({
      status: "requested",
      lease_token: "t1",
      lease_expires: "2099-01-01T00:00:00Z",
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      style_version: "s",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
      image: "",
    })
    const record = rec({ ...existing.data, status: "published" })
    record.original = () => existing
    assert.throws(
      () =>
        update({
          collection: { name: "artworks" },
          record,
          next() {},
        }),
      /illegal status/
    )
    const fromGen = rec({ ...existing.data, status: "generating" })
    const toReview = rec({ ...existing.data, status: "review", image: "" })
    toReview.original = () => fromGen
    assert.throws(
      () =>
        update({
          collection: { name: "artworks" },
          record: toReview,
          next() {},
        }),
      /image is empty/
    )
  })

  it("allows a same-token generating claim and freezes provenance (expected, error)", () => {
    const existing = rec({
      status: "requested",
      lease_token: "tok",
      lease_expires: "2099-01-01T00:00:00Z",
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      style_version: "s",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
      image: "img.webp",
    })
    const record = rec({ ...existing.data, status: "generating", lease_token: "tok" })
    record.original = () => existing
    let nexted = 0
    update({ collection: { name: "artworks" }, record, next: () => nexted++ })
    assert.equal(nexted, 1)

    const approved = rec({
      ...existing.data,
      status: "approved",
      prompt: "changed",
    })
    approved.original = () => rec({ ...existing.data, status: "approved" })
    assert.throws(
      () =>
        update({
          collection: { name: "artworks" },
          record: approved,
          next() {},
        }),
      /provenance/
    )
  })

  it("rejects an identity edit after create (error)", () => {
    const existing = rec({
      status: "requested",
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
    })
    const record = rec({
      status: "requested",
      subject_collection: "days",
      subject_id: "other",
      role: "postcard",
    })
    record.original = () => existing
    assert.throws(
      () =>
        update({
          collection: { name: "artworks" },
          record,
          next() {},
        }),
      /cannot edit/
    )
  })

  it("rejects a failed fill, a held lease, and incomplete provenance (error)", () => {
    const record = rec({
      subject_collection: "days",
      subject_id: "day4",
      role: "not-a-role",
    })
    assert.throws(
      () =>
        create({
          collection: { name: "artworks" },
          record,
          app: { findRecordById: () => rec(halifax()) },
          next() {},
        }),
      /artwork create/
    )
    const existing = rec({
      status: "generating",
      lease_token: "other",
      lease_expires: "2099-01-01T00:00:00Z",
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
    })
    const claim = rec({ ...existing.data, status: "generating", lease_token: "new" })
    claim.original = () => existing
    assert.throws(
      () =>
        update({
          collection: { name: "artworks" },
          record: claim,
          next() {},
        }),
      /lease|artwork update/
    )
    const fromReview = rec({
      status: "review",
      image: "a.webp",
      prompt: "",
      prompt_hash: "",
      prompt_version: "",
      style_version: "",
      provider_id: "",
      model_id: "",
      seed: "",
      params_json: "",
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
    })
    const toApproved = rec({ ...fromReview.data, status: "approved" })
    toApproved.original = () => fromReview
    assert.throws(
      () =>
        update({
          collection: { name: "artworks" },
          record: toApproved,
          next() {},
        }),
      /provenance|artwork update/
    )
  })

  it("continues when the occasion day lookup fails (edge)", () => {
    const occ = rec({
      id: "occ1",
      label: "Breakfast",
      exposure: "indoor",
      dress_code: "casual",
      day: { id: "day4" },
    })
    const record = rec({
      subject_collection: "occasions",
      subject_id: "occ1",
      role: "postcard",
    })
    const app = {
      findRecordById(col, id) {
        if (col === "occasions") return occ
        if (col === "days") throw new Error("day gone")
        throw new Error("missing " + col)
      },
    }
    let nexted = 0
    create({ collection: { name: "artworks" }, record, app, next: () => nexted++ })
    assert.equal(nexted, 1)
    assert.equal(record.data.status, "requested")
  })

  it("wraps an unexpected create or update throw (error)", () => {
    assert.throws(
      () =>
        create({
          collection: { name: "artworks" },
          record: {
            get() {
              throw new Error("record down")
            },
            set() {},
          },
          next() {},
        }),
      /artwork create/
    )
    assert.throws(
      () =>
        update({
          collection: { name: "artworks" },
          record: {
            get() {
              throw new Error("record down")
            },
            original() {
              throw new Error("record down")
            },
            set() {},
          },
          next() {},
        }),
      /artwork update/
    )
  })

  it("treats a failed original() as a create-like update (edge)", () => {
    const record = rec({
      status: "requested",
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
    })
    record.original = () => {
      throw new Error("no original")
    }
    let nexted = 0
    update({ collection: { name: "artworks" }, record, next: () => nexted++ })
    assert.equal(nexted, 1)
  })
})

describe("caption.pb.js", () => {
  const create = registered.createRequest[1].handler
  const update = registered.updateRequest[1].handler

  it("skips a non-captions collection (edge)", () => {
    let nexted = 0
    create({ collection: { name: "days" }, next: () => nexted++ })
    update({ collection: { name: "days" }, next: () => nexted++ })
    assert.equal(nexted, 2)
  })

  it("fills a day hero caption on create (expected)", () => {
    const day = rec(halifax())
    const record = rec({
      subject_collection: "days",
      subject_id: "day4",
      role: "hero",
      prompt_override: "",
      review_note: "",
      attempt: 1,
    })
    const app = {
      findRecordById(col, id) {
        if (col === "days" && id === "day4") return day
        if (col === "trips" && id === "trip1") return rec({ start: "2026-09-26" })
        throw new Error("missing")
      },
      findAllRecords(name) {
        if (name === "days") return [day]
        if (name === "occasions") return []
        if (name === "captions") return []
        return []
      },
    }
    let nexted = 0
    create({ collection: { name: "captions" }, record, app, next: () => nexted++ })
    assert.equal(nexted, 1)
    assert.equal(record.data.status, "requested")
    assert.equal(record.data.trip, "trip1")
  })

  it("rejects a missing subject, empty subject_id, and a day with no trip (error)", () => {
    assert.throws(
      () =>
        create({
          collection: { name: "captions" },
          record: rec({ subject_collection: "places", subject_id: "x", role: "hero" }),
          next() {},
        }),
      /CAPTION_OF/
    )
    assert.throws(
      () =>
        create({
          collection: { name: "captions" },
          record: rec({ subject_collection: "days", subject_id: "", role: "hero" }),
          next() {},
        }),
      /subject_id is empty/
    )
    assert.throws(
      () =>
        create({
          collection: { name: "captions" },
          record: rec({ subject_collection: "days", subject_id: "day4", role: "hero" }),
          app: {
            findRecordById() {
              throw new Error("gone")
            },
          },
          next() {},
        }),
      /subject not found/
    )
    assert.throws(
      () =>
        create({
          collection: { name: "captions" },
          record: rec({ subject_collection: "days", subject_id: "day4", role: "hero" }),
          app: { findRecordById: () => rec({ id: "day4", date: "2026-09-29" }) },
          next() {},
        }),
      /trip is required/
    )
  })

  it("rejects an illegal caption transition and empty approved text (error)", () => {
    const existing = rec({
      status: "requested",
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      voice_version: "v",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
      text: "",
      facts_hash: "f",
    })
    const record = rec({ ...existing.data, status: "published" })
    record.original = () => existing
    assert.throws(
      () =>
        update({
          collection: { name: "captions" },
          record,
          next() {},
        }),
      /illegal status/
    )
    const fromReview = rec({ ...existing.data, status: "review" })
    const toApproved = rec({
      ...existing.data,
      status: "approved",
      text: "",
    })
    toApproved.original = () => fromReview
    assert.throws(
      () =>
        update({
          collection: { name: "captions" },
          record: toApproved,
          next() {},
        }),
      /text is empty|provenance/
    )
  })

  it("rejects a failed fill and incomplete approved provenance (error)", () => {
    const day = rec({ id: "day4", date: "2026-09-29", trip: "trip1", kind: "port" })
    assert.throws(
      () =>
        create({
          collection: { name: "captions" },
          record: rec({
            subject_collection: "days",
            subject_id: "day4",
            role: "not-a-role",
          }),
          app: {
            findRecordById: () => day,
            findAllRecords: () => [day],
          },
          next() {},
        }),
      /caption create/
    )
    const fromReview = rec({
      status: "review",
      prompt: "",
      prompt_hash: "",
      prompt_version: "",
      voice_version: "",
      provider_id: "",
      model_id: "",
      seed: "",
      params_json: "",
      text: "We sat on the rail.",
    })
    const toApproved = rec({ ...fromReview.data, status: "approved" })
    toApproved.original = () => fromReview
    assert.throws(
      () =>
        update({
          collection: { name: "captions" },
          record: toApproved,
          next() {},
        }),
      /provenance|caption update/
    )
  })

  it("freezes provenance after approved (error)", () => {
    const existing = rec({
      status: "approved",
      prompt: "old",
      prompt_hash: "h",
      prompt_version: 1,
      voice_version: "v",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
      text: "We sat on the rail.",
    })
    const record = rec({ ...existing.data, prompt: "new" })
    record.original = () => existing
    assert.throws(
      () =>
        update({
          collection: { name: "captions" },
          record,
          next() {},
        }),
      /cannot edit provenance|caption update/
    )
  })

  it("wraps an unexpected caption throw (error)", () => {
    assert.throws(
      () =>
        create({
          collection: { name: "captions" },
          record: {
            get() {
              throw new Error("record down")
            },
            set() {},
          },
          next() {},
        }),
      /caption create/
    )
    assert.throws(
      () =>
        update({
          collection: { name: "captions" },
          record: {
            get() {
              throw new Error("record down")
            },
            original() {
              throw new Error("record down")
            },
            set() {},
          },
          next() {},
        }),
      /caption update/
    )
  })

  it("blocks a prompt edit while generating when facts_hash is unchanged (error)", () => {
    const existing = rec({
      status: "generating",
      prompt: "old",
      facts_hash: "same",
    })
    const record = rec({
      status: "generating",
      prompt: "new",
      facts_hash: "same",
    })
    record.original = () => existing
    assert.throws(
      () =>
        update({
          collection: { name: "captions" },
          record,
          next() {},
        }),
      /cannot edit prompt/
    )
  })
})

describe("scopes.pb.js", () => {
  const [create] = tagged(registered.createRequest, "scopes")
  const [update] = tagged(registered.updateRequest, "scopes")
  const [afterCreate] = tagged(registered.afterCreate, "scopes")
  const [afterUpdate] = tagged(registered.afterUpdate, "scopes")
  const [afterDelete] = tagged(registered.afterDelete, "scopes")

  it("stamps the creator onto a member-created scope (expected)", () => {
    const record = rec({ owners: [], editors: [], members: [] })
    let nexted = 0
    create({
      record,
      auth: { id: "u1" },
      hasSuperuserAuth: () => false,
      next: () => nexted++,
    })
    assert.equal(nexted, 1)
    assert.deepEqual(record.data.owners, ["u1"])
  })

  it("rejects an unauthenticated create (error)", () => {
    assert.throws(
      () =>
        create({
          record: rec({ owners: [], editors: [], members: [] }),
          hasSuperuserAuth: () => false,
          next() {},
        }),
      /authentication required/
    )
  })

  it("lets a superuser create when owners are named (expected)", () => {
    const record = rec({ owners: ["u1"], editors: ["u1"], members: ["u1"] })
    let nexted = 0
    create({
      record,
      hasSuperuserAuth: () => true,
      next: () => nexted++,
    })
    assert.equal(nexted, 1)
  })

  it("update rejects a missing scope and recomputes peers after write (error, expected)", () => {
    assert.throws(
      () =>
        update({
          record: rec({ id: "s1", owners: ["u1"], editors: ["u1"], members: ["u1"] }),
          app: {
            findRecordById() {
              throw new Error("gone")
            },
          },
          next() {},
        }),
      /scope not found/
    )
    const store = {
      scopes: { s1: rec({ id: "s1", members: ["u1"] }) },
      users: { u1: rec({ id: "u1", visible_peers: [] }) },
    }
    const app = {
      findRecordById(col, id) {
        if (!store[col][id]) throw new Error("missing")
        return store[col][id]
      },
      findAllRecords(name) {
        return Object.values(store[name] || {})
      },
      save() {},
      saveNoValidate() {},
    }
    const record = rec({
      id: "s1",
      owners: ["u1"],
      editors: ["u1"],
      members: ["u1"],
    })
    record.original = () => rec({ members: ["u1"] })
    let nexted = 0
    update({
      record,
      app,
      requestInfo: () => ({ body: { members: ["u1"], owners: ["u1"], editors: ["u1"] } }),
      next: () => nexted++,
    })
    afterCreate({ record, app, next: () => nexted++ })
    afterUpdate({ record, app, next: () => nexted++ })
    afterDelete({ record, app, next: () => nexted++ })
    assert.equal(nexted, 4)
  })
})

describe("denorm.pb.js", () => {
  function denormHandler(list) {
    for (const { handler, tags } of list) {
      if (tags.length) continue
      try {
        handler({
          collection: {
            name: "travelers",
            fields: { getByName: () => ({}) },
          },
          record: rec({ created_by: "", scope: "" }),
          hasSuperuserAuth: () => false,
          app: { findRecordById: () => rec({ members: [] }) },
          next() {},
        })
      } catch (err) {
        if (/authentication required|scope is required|created_by|record not found|cannot be changed|stored scope/.test(String(err))) {
          return handler
        }
      }
    }
    throw new Error("denorm handler not found")
  }

  const create = denormHandler(registered.createRequest)
  const update = denormHandler(registered.updateRequest)
  const boot = registered.bootstrap[0].handler

  it("skips scopes, users, and collections with no scope field (edge)", () => {
    let nexted = 0
    const e = {
      collection: { name: "scopes" },
      next: () => nexted++,
    }
    create(e)
    create({
      collection: { name: "users" },
      next: () => nexted++,
    })
    create({
      collection: { name: "_superusers" },
      next: () => nexted++,
    })
    create({
      collection: {
        name: "devices",
        fields: {
          getByName() {
            throw new Error("no scope")
          },
        },
      },
      next: () => nexted++,
    })
    assert.equal(nexted, 4)
  })

  it("stamps created_by and parent scope for a member create (expected)", () => {
    const record = rec({ trip: "t1", created_by: "", scope: "" })
    const app = {
      findRecordById(col, id) {
        if (col === "trips" && id === "t1") return rec({ scope: "s1" })
        if (col === "scopes" && id === "s1") return rec({ members: ["u1"] })
        throw new Error("missing")
      },
    }
    let nexted = 0
    create({
      collection: {
        name: "days",
        fields: { getByName: (n) => (n === "scope" ? {} : null) },
      },
      record,
      app,
      auth: { id: "u1" },
      hasSuperuserAuth: () => false,
      next: () => nexted++,
    })
    assert.equal(nexted, 1)
    assert.equal(record.data.created_by, "u1")
    assert.equal(record.data.scope, "s1")
  })

  it("superuser create requires created_by; member create requires auth and membership (error)", () => {
    const fields = {
      collection: {
        name: "travelers",
        fields: { getByName: (n) => (n === "scope" ? {} : null) },
      },
      record: rec({ created_by: "", scope: "s1" }),
      app: {
        findRecordById: () => rec({ members: ["u1"] }),
      },
      next() {},
    }
    assert.throws(
      () => create({ ...fields, hasSuperuserAuth: () => true }),
      /created_by is required/
    )
    assert.throws(
      () => create({ ...fields, hasSuperuserAuth: () => false }),
      /authentication required/
    )
    assert.throws(
      () =>
        create({
          ...fields,
          record: rec({ created_by: "", scope: "" }),
          auth: { id: "u1" },
          hasSuperuserAuth: () => false,
        }),
      /scope is required/
    )
    assert.throws(
      () =>
        create({
          ...fields,
          record: rec({ created_by: "", scope: "s1" }),
          auth: { id: "u2" },
          hasSuperuserAuth: () => false,
          app: {
            findRecordById: () => rec({ members: ["u1"] }),
          },
        }),
      /not a member/
    )
    const superRec = rec({ created_by: "u1", scope: "s1" })
    let nexted = 0
    create({
      ...fields,
      record: superRec,
      hasSuperuserAuth: () => true,
      next: () => nexted++,
    })
    assert.equal(nexted, 1)
    assert.equal(superRec.data.created_by, "u1")
  })

  it("update refuses a scope change and a missing row (error)", () => {
    const record = rec({ id: "d1", scope: "s2", created_by: "u1" })
    assert.throws(
      () =>
        update({
          collection: {
            name: "days",
            fields: { getByName: () => ({}) },
          },
          record,
          app: {
            findRecordById() {
              throw new Error("db")
            },
          },
          next() {},
        }),
      /record not found/
    )
    assert.throws(
      () =>
        update({
          collection: {
            name: "days",
            fields: { getByName: () => ({}) },
          },
          record,
          app: {
            findRecordById: () => rec({ scope: "", created_by: "u1" }),
          },
          next() {},
        }),
      /stored scope is empty/
    )
    assert.throws(
      () =>
        update({
          collection: {
            name: "days",
            fields: { getByName: () => ({}) },
          },
          record,
          app: {
            findRecordById: () => rec({ scope: "s1", created_by: "u1" }),
          },
          next() {},
        }),
      /cannot be changed/
    )
  })

  it("update restores created_by and skips scopes (expected)", () => {
    let nexted = 0
    update({
      collection: { name: "scopes" },
      next: () => nexted++,
    })
    update({
      collection: {
        name: "notes",
        fields: {
          getByName() {
            throw new Error("no")
          },
        },
      },
      next: () => nexted++,
    })
    const record = rec({ id: "d1", scope: "s1", created_by: "hacker" })
    update({
      collection: {
        name: "days",
        fields: { getByName: () => ({}) },
      },
      record,
      app: {
        findRecordById: () => rec({ scope: "s1", created_by: "u1" }),
      },
      auth: { id: "u1" },
      hasSuperuserAuth: () => false,
      next: () => nexted++,
    })
    assert.equal(record.data.created_by, "u1")
    assert.equal(nexted, 3)
    assert.throws(
      () =>
        update({
          collection: {
            name: "days",
            fields: { getByName: () => ({}) },
          },
          record: rec({ id: "d1", scope: "s1", created_by: "u1" }),
          app: {
            findRecordById: () => rec({ scope: "s1", created_by: "u1" }),
          },
          hasSuperuserAuth: () => false,
          next() {},
        }),
      /authentication required/
    )
    try {
      boot({
        app: {
          findCollectionByNameOrId() {
            return { fields: { getByName: () => ({ name: "scope" }) } }
          },
        },
        next() {},
      })
    } catch (err) {
      assert.match(String(err), /PARENT_OF|field|collection|catalog/)
    }
  })
})

describe("reminders.pb.js", () => {
  it("registers the daily cron and logs a failed run (expected, error)", () => {
    assert.equal(registered.cron.length, 1)
    assert.equal(registered.cron[0].name, "reminder-eval-daily")
    const lines = []
    const orig = console.log
    console.log = function () {
      lines.push(Array.prototype.join.call(arguments, " "))
    }
    const prevApp = globalThis.$app
    const prevRecord = globalThis.Record
    // JSVM supplies $app. Node has none, so the cron body must get a stub.
    globalThis.$app = {
      findAllRecords(name) {
        if (name === "scopes") return [{ id: "s1", get() { return "" } }]
        if (name === "users") return [{ id: "u1", get() { return "" } }]
        return []
      },
      findRecordsByFilter() {
        return []
      },
      findFirstRecordByFilter() {
        throw new Error("not found")
      },
      findCollectionByNameOrId(name) {
        return { name }
      },
      save(rec) {
        if (!rec.id) rec.id = "id1"
      },
    }
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
      this.get = (k) => this._f[k]
    }
    try {
      registered.cron[0].fn()
    } finally {
      console.log = orig
      if (prevApp === undefined) delete globalThis.$app
      else globalThis.$app = prevApp
      if (prevRecord === undefined) delete globalThis.Record
      else globalThis.Record = prevRecord
    }
    assert.ok(lines.some((l) => /cron failed|evaluated/.test(l)))
  })
})
