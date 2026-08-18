/**
 * Load the album media list route under mocked JSVM globals.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

const registered = []

globalThis.__hooks = hooksDir
globalThis.$apis = {
  requireAuth() {
    return "auth"
  },
}
globalThis.routerAdd = function (method, path, handler, mw) {
  registered.push({ method, path, handler, mw })
}

require(join(hooksDir, "album_exclusions.pb.js"))

describe("album_exclusions album media route", () => {
  it("registers GET /api/tp/albums/{id}/media (expected)", () => {
    assert.equal(registered.length, 1)
    assert.equal(registered[0].method, "GET")
    assert.equal(registered[0].path, "/api/tp/albums/{id}/media")
    assert.equal(registered[0].mw, "auth")
  })

  it("delegates to handleAlbumMediaList (expected)", () => {
    const sent = []
    const e = {
      auth: { id: "u1" },
      pathParam() {
        return "aKeep"
      },
      app: {
        findRecordById(col, id) {
          if (col === "albums") return { scope: "s1" }
          if (col === "scopes") return { members: ["u1"] }
          throw new Error("missing " + col + "/" + id)
        },
        findRecordsByFilter() {
          return [{ id: "j2", album: "aKeep", memory: "m2" }]
        },
        findAllRecords() {
          return []
        },
      },
      json(status, body) {
        sent.push({ status, body })
        return { status, body }
      },
    }
    const out = registered[0].handler(e)
    assert.equal(out.status, 200)
    assert.deepEqual(out.body.items, [
      { id: "j2", album: "aKeep", memory: "m2" },
    ])
    assert.equal(sent.length, 1)
  })
})
