/**
 * PocketBase sorts pb_migrations by filename. A unix-timestamp name
 * runs after every NNN_ file and can double-apply fields. Resolving
 * a collection by a generated pbc_ id fails after a delete-and-recreate
 * under a new name. Replay uses a throwaway directory only.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, readdirSync, readFileSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  filenamesAfterNumbered,
  generatedCollectionIds,
  replayMigrations,
} from "../support/replay_migrations.js"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const migDir = join(root, "pb/pb_migrations")

function migrationNames() {
  return readdirSync(migDir).filter((n) => n.endsWith(".js"))
}

describe("migration filename sort", () => {
  it("returns no names when every file is numbered", () => {
    assert.deepEqual(
      filenamesAfterNumbered(["001_a.js", "012_b.js", "017_c.js"]),
      []
    )
  })

  it("flags a unix-timestamp name that sorts after a numbered file", () => {
    assert.deepEqual(
      filenamesAfterNumbered([
        "001_a.js",
        "017_b.js",
        "1786677406_updated_artworks.js",
      ]),
      ["1786677406_updated_artworks.js"]
    )
  })

  it("treats a tree with no numbered file as a hazard", () => {
    assert.deepEqual(filenamesAfterNumbered(["1786677406_x.js"]), [
      "1786677406_x.js",
    ])
  })

  it("no live migration filename sorts after a numbered one", () => {
    assert.deepEqual(filenamesAfterNumbered(migrationNames()), [])
  })
})

describe("migration collection id lookup", () => {
  it("accepts findCollectionByNameOrId by collection name", () => {
    assert.deepEqual(
      generatedCollectionIds(
        'const tasks = app.findCollectionByNameOrId("tasks")'
      ),
      []
    )
  })

  it("flags findCollectionByNameOrId by a pbc_ id", () => {
    assert.deepEqual(
      generatedCollectionIds(
        'const collection = app.findCollectionByNameOrId("pbc_3803077854")'
      ),
      ["pbc_3803077854"]
    )
  })

  it("flags a similar generated id that is not the pbc_ prefix", () => {
    assert.deepEqual(
      generatedCollectionIds(
        "app.findCollectionByNameOrId('col_3803077854')"
      ),
      ["col_3803077854"]
    )
  })

  it("no live migration resolves a collection by a generated id", () => {
    const hits = []
    for (const name of migrationNames()) {
      const ids = generatedCollectionIds(
        readFileSync(join(migDir, name), "utf8")
      )
      for (const id of ids) hits.push(name + ":" + id)
    }
    assert.deepEqual(hits, [])
  })
})

describe("migration replay", () => {
  it("refuses a production or repo data directory", () => {
    assert.throws(
      () =>
        replayMigrations({
          dataDir: "Z:\\Dad\\Coding\\TripPlanner\\pb\\pb_data",
        }),
      /refusing/
    )
    assert.throws(
      () =>
        replayMigrations({
          dataDir: join(root, "pb/pb_data"),
        }),
      /refusing/
    )
  })

  it("apply, revert, and re-apply succeed on a throwaway data directory", { timeout: 180000 }, () => {
    const dataDir = mkdtempSync(join(tmpdir(), "tp-mig-replay-"))
    try {
      const result = replayMigrations({ dataDir })
      assert.equal(result.firstUp.status, 0, result.firstUp.text)
      assert.equal(result.down.status, 0, result.down.text)
      assert.equal(result.secondUp.status, 0, result.secondUp.text)
    } finally {
      rmSync(dataDir, { recursive: true, force: true })
    }
  })
})
