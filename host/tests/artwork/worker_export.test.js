/**
 * Worker auto-export after a queue pass (Kelby: no approval step).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  existsSync,
  mkdtempSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { exportAfterQueue } from "../../tools/artwork-auto-export.mjs"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()

const APPROVED = {
  id: "a1",
  subject_key: "days:canada/halifax",
  role: "postcard",
  status: "approved",
  image_sha256: "aabbccddeeff0011",
  width: 1080,
  height: 720,
  updated: "2026-08-13 12:00:00",
  bundle_key: "day4-halifax",
  image: "halifax.png",
}

const DAY = {
  date: "2026-09-28",
  country: "Canada",
  port_name: "Halifax",
  kind: "port",
}

function fakePb({ artworks, days, occasions }) {
  return {
    collection(name) {
      if (name === "days") {
        return {
          getFullList: async () => (days || []).slice(),
        }
      }
      // The export stamps occasion keys too since TDD step 2.8, so the fake
      // has to answer for the collection it now reads.
      if (name === "occasions") {
        return {
          getFullList: async () => (occasions || []).slice(),
        }
      }
      if (name !== "artworks") {
        throw new Error("missing collection " + name)
      }
      return {
        getFullList: async ({ filter } = {}) => {
          const list = artworks || []
          if (!filter) return list.slice()
          if (filter.includes("published") && filter.includes("approved")) {
            return list.filter(
              (r) => r.status === "approved" || r.status === "published"
            )
          }
          if (filter.includes("published")) {
            return list.filter((r) => r.status === "published")
          }
          if (filter.includes("approved")) {
            return list.filter((r) => r.status === "approved")
          }
          if (filter.includes("review")) {
            return list.filter((r) => r.status === "review")
          }
          return list.slice()
        },
        update: async (id, patch) => {
          const row = artworks.find((r) => r.id === id)
          if (row) Object.assign(row, patch)
          return { id, ...patch }
        },
      }
    },
  }
}

function tempWorkspace() {
  const dir = mkdtempSync(join(tmpdir(), "tp-worker-export-"))
  const destDir = join(dir, "artwork")
  const fixturePath = join(dir, "escape_day6.json")
  writeFileSync(
    fixturePath,
    JSON.stringify({
      label: "design fixture - not sync",
      days: [{ date: "2026-09-28", portTitle: "Halifax, Canada" }],
    }) + "\n"
  )
  return { dir, destDir, fixturePath }
}

function readFixture(fixturePath) {
  return JSON.parse(readFileSync(fixturePath, "utf8"))
}

describe("exportAfterQueue", () => {
  it("exports and stamps when processed>=1 and rows are approved (expected)", async () => {
    const ws = tempWorkspace()
    try {
      const artworks = [{ ...APPROVED }]
      const result = await exportAfterQueue({ scope: "scopeA",
        processed: 1,
        pb: fakePb({ artworks, days: [DAY] }),
        destDir: ws.destDir,
        fixturePath: ws.fixturePath,
        convertImage: async (bytes) => bytes,
        downloadImage: async () => Buffer.from("halifax-postcard"),
      })
      assert.equal(result.ok, true)
      assert.equal(existsSync(join(ws.destDir, "artwork_manifest.json")), true)
      assert.equal(readFixture(ws.fixturePath).days[0].artworkKey, "day4-halifax")
    } finally {
      rmSync(ws.dir, { recursive: true, force: true })
    }
  })

  it("does not export or stamp when processed===0 (edge)", async () => {
    const ws = tempWorkspace()
    let exported = 0
    let stamped = 0
    try {
      const result = await exportAfterQueue({ scope: "scopeA",
        processed: 0,
        pb: fakePb({ artworks: [{ ...APPROVED }], days: [DAY] }),
        destDir: ws.destDir,
        fixturePath: ws.fixturePath,
        convertImage: async (bytes) => bytes,
        downloadImage: async () => Buffer.from("halifax-postcard"),
        runExport: async () => {
          exported += 1
          return { ok: true }
        },
        writeStampedFixture: () => {
          stamped += 1
          return {}
        },
      })
      assert.equal(result.ok, true)
      assert.equal(exported, 0)
      assert.equal(stamped, 0)
      assert.equal(existsSync(join(ws.destDir, "artwork_manifest.json")), false)
      assert.equal("artworkKey" in readFixture(ws.fixturePath).days[0], false)
    } finally {
      rmSync(ws.dir, { recursive: true, force: true })
    }
  })

  it("does not export or stamp on dry-run (edge)", async () => {
    let exported = 0
    let stamped = 0
    const result = await exportAfterQueue({ scope: "scopeA",
      processed: 2,
      dryRun: true,
      pb: {},
      destDir: join(tmpdir(), "tp-worker-export-unused"),
      fixturePath: join(tmpdir(), "tp-worker-fixture-unused.json"),
      runExport: async () => {
        exported += 1
        return { ok: true }
      },
      writeStampedFixture: () => {
        stamped += 1
        return {}
      },
    })
    assert.equal(result.ok, true)
    assert.equal(exported, 0)
    assert.equal(stamped, 0)
  })

  it("returns ok:false with issues and does not stamp when runExport fails (error)", async () => {
    const ws = tempWorkspace()
    let stamped = 0
    try {
      const result = await exportAfterQueue({ scope: "scopeA",
        processed: 1,
        pb: fakePb({
          artworks: [{ ...APPROVED, image_sha256: "" }],
          days: [DAY],
        }),
        destDir: ws.destDir,
        fixturePath: ws.fixturePath,
        convertImage: async (bytes) => bytes,
        downloadImage: async () => Buffer.from("x"),
        writeStampedFixture: () => {
          stamped += 1
          return {}
        },
      })
      assert.equal(result.ok, false)
      assert.ok(Array.isArray(result.issues) && result.issues.length > 0)
      assert.equal(stamped, 0)
      assert.equal(existsSync(join(ws.destDir, "artwork_manifest.json")), false)
      assert.equal("artworkKey" in readFixture(ws.fixturePath).days[0], false)
    } finally {
      rmSync(ws.dir, { recursive: true, force: true })
    }
  })

  it("returns ok:false and does not throw when pb collections are missing (boundary)", async () => {
    const ws = tempWorkspace()
    try {
      const missing = await exportAfterQueue({ scope: "scopeA",
        processed: 1,
        pb: {},
        destDir: ws.destDir,
        fixturePath: ws.fixturePath,
        convertImage: async (bytes) => bytes,
      })
      assert.equal(missing.ok, false)
      assert.ok(Array.isArray(missing.issues) && missing.issues.length > 0)
      const throws = await exportAfterQueue({ scope: "scopeA",
        processed: 1,
        pb: {
          collection() {
            throw new Error("missing collection")
          },
        },
        destDir: ws.destDir,
        fixturePath: ws.fixturePath,
        convertImage: async (bytes) => bytes,
      })
      assert.equal(throws.ok, false)
      assert.ok(throws.issues.some((i) => /missing collection/.test(i)))
      assert.equal(existsSync(join(ws.destDir, "artwork_manifest.json")), false)
      assert.equal("artworkKey" in readFixture(ws.fixturePath).days[0], false)
    } finally {
      rmSync(ws.dir, { recursive: true, force: true })
    }
  })
})

describe("artwork-worker CLI", () => {
  it("calls exportAfterQueue after processQueue and does not call artwork-review (source)", () => {
    const src = readFileSync(join(root, "host/tools", "artwork-worker.mjs"), "utf8")
    const helper = readFileSync(
      join(root, "host/tools", "artwork-auto-export.mjs"),
      "utf8"
    )
    const queueAt = src.indexOf("processQueue(")
    const exportAt = src.indexOf("exportAfterQueue(")
    assert.ok(queueAt > 0)
    assert.ok(exportAt > queueAt)
    assert.match(src, /convertToDeliverWebp/)
    assert.doesNotMatch(src, /artwork-review/)
    assert.doesNotMatch(helper, /artwork-review/)
    assert.doesNotMatch(helper, /requestArtwork/)
    assert.doesNotMatch(helper, /status:\s*["']approved["']/)
  })
})
