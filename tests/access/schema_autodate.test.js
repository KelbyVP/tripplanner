/**
 * Live schema: autodate on every collection; rev + contested_fields
 * only on collections define() creates with a scope relation.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readdirSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { hasPb, authAdmin } from "../support/harness.js"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const migDir = join(root, "pb/pb_migrations")

/** Reference data and the two spine collections are not traveler rows. */
const EXCLUDED_FROM_SYNC = new Set([
  "users",
  "scopes",
  "places",
  "facts",
  "sources",
  "invites",
  "claims",
  "ships",
  "decks",
  "cabins",
])

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function liveBaseCollections(cols) {
  return cols.filter((c) => c.type !== "view" && !c.name.startsWith("_"))
}

describe("schema autodate and sync stamps", { skip: !hasPb }, () => {
  let live

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    live = liveBaseCollections(cols)
  })

  it("all 41 collections carry created and updated autodate, and the synced set carries rev and contested_fields", () => {
    assert.equal(live.length, 41)

    const missingAutodate = []
    const missingSync = []
    for (const col of live) {
      const created = fieldByName(col, "created")
      const updated = fieldByName(col, "updated")
      if (!created || created.type !== "autodate") {
        missingAutodate.push(col.name + ".created")
      } else if (created.onCreate !== true || created.onUpdate !== false) {
        missingAutodate.push(col.name + ".created.onCreate/onUpdate")
      }
      if (!updated || updated.type !== "autodate") {
        missingAutodate.push(col.name + ".updated")
      } else if (updated.onCreate !== true || updated.onUpdate !== true) {
        missingAutodate.push(col.name + ".updated.onCreate/onUpdate")
      }

      if (!fieldByName(col, "scope")) continue
      const rev = fieldByName(col, "rev")
      const contested = fieldByName(col, "contested_fields")
      if (!rev || rev.type !== "number") missingSync.push(col.name + ".rev")
      if (!contested || contested.type !== "json") {
        missingSync.push(col.name + ".contested_fields")
      }
    }
    assert.deepEqual(missingAutodate, [])
    assert.deepEqual(missingSync, [])
  })

  it("no excluded collection carries rev or contested_fields", () => {
    const missing = []
    const extra = []
    for (const name of EXCLUDED_FROM_SYNC) {
      const col = live.find((c) => c.name === name)
      if (!col) {
        missing.push(name)
        continue
      }
      if (fieldByName(col, "rev")) extra.push(name + ".rev")
      if (fieldByName(col, "contested_fields")) {
        extra.push(name + ".contested_fields")
      }
    }
    assert.deepEqual(missing, [])
    assert.deepEqual(extra, [])

    for (const col of live) {
      if (fieldByName(col, "scope")) continue
      assert.equal(fieldByName(col, "rev"), null, col.name + " rev")
      assert.equal(
        fieldByName(col, "contested_fields"),
        null,
        col.name + " contested_fields"
      )
    }
  })
})

describe("retired machine-named artworks autodate migration", () => {
  it("1786677406_updated_artworks.js is absent from pb/pb_migrations", () => {
    const names = readdirSync(migDir)
    assert.equal(
      names.includes("1786677406_updated_artworks.js"),
      false
    )
    assert.equal(
      existsSync(join(migDir, "1786677406_updated_artworks.js")),
      false
    )
  })
})
