/**
 * Pure subtract for album_media minus album_exclusions.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

class NotFoundError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "NotFoundError"
  }
}
class UnauthorizedError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "UnauthorizedError"
  }
}
class BadRequestError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "BadRequestError"
  }
}

globalThis.NotFoundError = NotFoundError
globalThis.UnauthorizedError = UnauthorizedError
globalThis.BadRequestError = BadRequestError
globalThis.__hooks = hooksDir

let lib

before(() => {
  lib = require(join(hooksDir, "album_exclusions_lib.js"))
})

function rec(fields) {
  return {
    get(name) {
      return fields[name]
    },
  }
}

describe("filterAlbumMedia", () => {
  it("drops one memory from one album and leaves the other album (expected)", () => {
    const media = [
      { id: "j1", album: "aKeep", memory: "m1" },
      { id: "j2", album: "aOther", memory: "m1" },
    ]
    const exclusions = [{ album: "aKeep", memory: "m1" }]
    const out = lib.filterAlbumMedia(media, exclusions)
    assert.deepEqual(
      out.map((r) => r.id),
      ["j2"]
    )
  })

  it("keeps every row when exclusions are empty (edge)", () => {
    const media = [{ id: "j1", album: "a1", memory: "m1" }]
    assert.deepEqual(lib.filterAlbumMedia(media, []), media)
    assert.deepEqual(lib.filterAlbumMedia(media, null), media)
  })

  it("reads PocketBase get() records (edge)", () => {
    const media = [rec({ album: "a1", memory: "m1" }), rec({ album: "a2", memory: "m1" })]
    const exclusions = [rec({ album: "a1", memory: "m1" })]
    const out = lib.filterAlbumMedia(media, exclusions)
    assert.equal(out.length, 1)
    assert.equal(out[0].get("album"), "a2")
  })

  it("returns an empty list for a missing media list (error)", () => {
    assert.deepEqual(lib.filterAlbumMedia(null, []), [])
    assert.deepEqual(lib.filterAlbumMedia(undefined, []), [])
  })

  it("reads nested id objects and ignores a throwing get (edge)", () => {
    const media = [
      { album: { id: "a1" }, memory: { id: "m1" } },
      { album: { id: "a2" }, memory: { id: "m1" } },
    ]
    const exclusions = [{ album: { id: "a1" }, memory: { id: "m1" } }]
    assert.deepEqual(
      lib.filterAlbumMedia(media, exclusions).map((r) => r.album.id),
      ["a2"]
    )
    const broken = {
      get() {
        throw new Error("get failed")
      },
    }
    assert.deepEqual(lib.filterAlbumMedia([broken], [{ album: "a1", memory: "m1" }]), [
      broken,
    ])
    assert.equal(lib.fieldOf(null, "album"), "")
    assert.equal(lib.asId(9), "")
  })
})

describe("isExcluded", () => {
  it("is true only for that album and memory (expected)", () => {
    const exclusions = [{ album: "a1", memory: "m1" }]
    assert.equal(lib.isExcluded("a1", "m1", exclusions), true)
    assert.equal(lib.isExcluded("a2", "m1", exclusions), false)
    assert.equal(lib.isExcluded("a1", "m2", exclusions), false)
  })

  it("is false for a blank id (edge)", () => {
    assert.equal(lib.isExcluded("", "m1", [{ album: "a1", memory: "m1" }]), false)
    assert.equal(lib.isExcluded("a1", "", [{ album: "a1", memory: "m1" }]), false)
    assert.equal(lib.isExcluded("a1", "m1", null), false)
  })
})

function listEvent(opts) {
  return {
    auth: opts.auth,
    pathParam: opts.pathParam,
    request: opts.request,
    app: opts.app,
    json(status, body) {
      return { status, body }
    },
  }
}

describe("handleAlbumMediaList", () => {
  it("returns the album after subtracting exclusions (expected)", () => {
    const e = listEvent({
      auth: { id: "u1" },
      pathParam: () => "aKeep",
      app: {
        findRecordById(col) {
          if (col === "albums") return rec({ scope: "s1" })
          if (col === "scopes") return rec({ members: ["u1", "u2"] })
          throw new Error("missing")
        },
        findRecordsByFilter() {
          return [
            { id: "j1", album: "aKeep", memory: "m1" },
            { id: "j2", album: "aKeep", memory: "m2" },
          ]
        },
        findAllRecords() {
          return [{ album: "aKeep", memory: "m1" }]
        },
      },
    })
    const out = lib.handleAlbumMediaList(e)
    assert.equal(out.status, 200)
    assert.deepEqual(out.body.items, [
      { id: "j2", album: "aKeep", memory: "m2" },
    ])
  })

  it("reads the id from request.pathValue and falls back to findAllRecords (edge)", () => {
    const e = listEvent({
      auth: { id: "u1" },
      request: {
        pathValue() {
          return "aKeep"
        },
      },
      app: {
        findRecordById(col) {
          if (col === "albums") return { scope: "s1" }
          if (col === "scopes") return { members: ["u1"] }
          throw new Error("missing")
        },
        findAllRecords(name) {
          if (name === "album_media") {
            return [
              { id: "j1", album: "aKeep", memory: "m1" },
              { id: "skip", album: "aOther", memory: "m1" },
            ]
          }
          return []
        },
      },
    })
    const out = lib.handleAlbumMediaList(e)
    assert.equal(out.body.items.length, 1)
    assert.equal(out.body.items[0].id, "j1")
  })

  it("refuses a missing auth, album, or outsider (error)", () => {
    assert.throws(() => lib.handleAlbumMediaList(null), /authentication required/)
    assert.throws(() => lib.handleAlbumMediaList({}), /authentication required/)
    assert.throws(
      () =>
        lib.handleAlbumMediaList({
          auth: { id: "u1" },
          pathParam: () => "",
          app: { findRecordById() {} },
        }),
      /album id is required/
    )
    assert.throws(
      () =>
        lib.handleAlbumMediaList({
          auth: { id: "u1" },
          pathParam: () => "a1",
          app: {},
        }),
      /findRecordById/
    )
    assert.throws(
      () =>
        lib.handleAlbumMediaList({
          auth: { id: "u1" },
          pathParam: () => "missing",
          app: {
            findRecordById() {
              throw new Error("no album")
            },
          },
        }),
      /not found/
    )
    assert.throws(
      () =>
        lib.handleAlbumMediaList({
          auth: { id: "u1" },
          pathParam: () => "a1",
          app: {
            findRecordById(col) {
              if (col === "albums") return { scope: "s1" }
              throw new Error("no scope")
            },
          },
        }),
      /not found/
    )
    assert.throws(
      () =>
        lib.handleAlbumMediaList({
          auth: { id: "outsider" },
          pathParam: () => "a1",
          app: {
            findRecordById(col) {
              if (col === "albums") return { scope: "s1" }
              if (col === "scopes") return { members: ["u1"] }
              throw new Error("missing")
            },
          },
        }),
      /not found/
    )
    assert.throws(
      () =>
        lib.handleAlbumMediaList({
          auth: { id: "u1" },
          pathParam: () => "a1",
          app: {
            findRecordById(col) {
              if (col === "albums") return { scope: "s1" }
              if (col === "scopes") return { members: ["u1"] }
              throw new Error("missing")
            },
          },
        }),
      /findRecordsByFilter/
    )
  })

  it("throws when exclusions cannot load and maps a row with no id (error)", () => {
    assert.throws(
      () =>
        lib.handleAlbumMediaList({
          auth: { id: "u1" },
          pathParam: () => "aKeep",
          app: {
            findRecordById(col) {
              if (col === "albums") return { scope: "s1" }
              if (col === "scopes") return { members: ["u1"] }
              throw new Error("missing")
            },
            findRecordsByFilter() {
              return [{ album: "aKeep", memory: "m2" }]
            },
          },
        }),
      /findAllRecords/
    )
    const e = listEvent({
      auth: { id: "u1" },
      pathParam: () => "aKeep",
      app: {
        findRecordById(col) {
          if (col === "albums") return { scope: "s1" }
          if (col === "scopes") return { members: ["u1"] }
          throw new Error("missing")
        },
        findRecordsByFilter() {
          return [{ album: "aKeep", memory: "m2" }]
        },
        findAllRecords() {
          return []
        },
      },
    })
    const out = lib.handleAlbumMediaList(e)
    assert.equal(out.body.items[0].id, "")
  })

  it("maps a get() id and treats a null exclusion list as empty (edge)", () => {
    const e = listEvent({
      auth: { id: "u1" },
      pathParam: () => "",
      request: {
        pathValue() {
          return "aKeep"
        },
      },
      app: {
        findRecordById(col) {
          if (col === "albums") return { scope: "s1" }
          if (col === "scopes") return { members: ["u1"] }
          throw new Error("missing")
        },
        findRecordsByFilter() {
          return [rec({ id: "via-get", album: "aKeep", memory: "m2" })]
        },
        findAllRecords() {
          return null
        },
      },
    })
    const out = lib.handleAlbumMediaList(e)
    assert.equal(out.body.items[0].id, "via-get")
  })

  it("reads a record id from get() and asIdList singles (edge)", () => {
    assert.deepEqual(lib.asIdList(null), [])
    assert.deepEqual(lib.asIdList("u1"), ["u1"])
    assert.deepEqual(lib.asIdList([{ id: "u1" }, ""]), ["u1"])
    const broken = {
      get() {
        throw new Error("id get failed")
      },
    }
    const e = listEvent({
      auth: { id: "u1" },
      pathParam: () => "aKeep",
      app: {
        findRecordById(col) {
          if (col === "albums") return { scope: "s1" }
          if (col === "scopes") return { members: "u1" }
          throw new Error("missing")
        },
        findRecordsByFilter() {
          return [broken]
        },
        findAllRecords() {
          return []
        },
      },
    })
    const out = lib.handleAlbumMediaList(e)
    assert.equal(out.body.items[0].id, "")
  })
})
