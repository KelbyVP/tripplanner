/**
 * Seam 7 — export tool to client assets (Brief 08).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, writeFileSync, readFileSync, existsSync, rmSync } from "node:fs"
import { join } from "node:path"
import { tmpdir } from "node:os"
import {
  deliverName,
  nextBundleVersion,
  pickPublishSet,
  planExport,
  applyExport,
  sha256Bytes,
  runExport,
  listDestFiles,
  readExistingManifest,
  deliverSizeFor,
  downloadArtworkImage,
  loadFixtureKeys,
} from "../../tools/export-artwork-bundle-lib.mjs"

describe("deliverName", () => {
  it("file name carries the content hash (expected)", () => {
    const name = deliverName("day4-halifax", "7f3a91c2abcdef")
    assert.equal(name, "day4-halifax.7f3a91c2.webp")
  })
})

describe("nextBundleVersion", () => {
  it("starts at .1 for a new date", () => {
    assert.equal(nextBundleVersion(null, "2026-08-13"), "2026.08.13.1")
  })
  it("raises n when the date matches (edge)", () => {
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.13.1" }, "2026-08-13"),
      "2026.08.13.2"
    )
  })
  it("starts at .1 when the stored date differs or version is missing (edge)", () => {
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.12.3" }, "2026-08-13"),
      "2026.08.13.1"
    )
    assert.equal(nextBundleVersion({}, "2026-08-13"), "2026.08.13.1")
  })
})

describe("planExport", () => {
  const approved = [
    {
      id: "a1",
      subject_key: "days:canada/halifax",
      role: "postcard",
      status: "approved",
      image_sha256: "aabbccddeeff0011",
      width: 1080,
      height: 720,
      updated: "2026-08-13 12:00:00",
      bundle_key: "day4-halifax",
    },
  ]

  it("one approved row yields one file and one manifest entry (expected)", () => {
    const plan = planExport({
      approved,
      existingFiles: [],
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, true, plan.issues && plan.issues.join("; "))
    assert.equal(plan.writes.length, 1)
    assert.equal(plan.writes[0].file, undefined)
    assert.equal(plan.writes[0].row.id, "a1")
    assert.equal(plan.manifest.entries["day4-halifax"].sha256, "aabbccddeeff0011")
    assert.equal(plan.manifest.entries["day4-halifax"].w, 1080)
    assert.equal(plan.manifest.entries["day4-halifax"].file, undefined)
  })

  it("dry-run writes nothing (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-dry-"))
    try {
      const plan = planExport({
        approved,
        existingFiles: [],
        todayUtc: "2026-08-13",
      })
      plan.dryRun = true
      const result = applyExport(plan, dir, () => {
        throw new Error("writer should not run")
      })
      assert.equal(result.ok, true)
      assert.equal(result.dryRun, true)
      assert.equal(existsSync(join(dir, "artwork_manifest.json")), false)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("published plus newer approved: newest writes, older is superseded (edge)", () => {
    const rows = [
      { ...approved[0], id: "old", status: "published", updated: "2026-08-12 10:00:00" },
      { ...approved[0], id: "new", status: "approved", updated: "2026-08-13 10:00:00" },
    ]
    const plan = planExport({
      approved: [rows[1]],
      published: [rows[0]],
      existingFiles: [],
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.publish.map((r) => r.id).join(), "new")
    assert.equal(plan.supersede.map((r) => r.id).join(), "old")
  })

  it("existing published file plus empty approved list keeps the file (expected)", () => {
    const plan = planExport({
      approved: [],
      published: [
        {
          id: "p1",
          status: "published",
          subject_key: "days:canada/halifax",
          role: "postcard",
          bundle_key: "day4-halifax",
          image_sha256: "renderhashxxxxxxxx",
        },
      ],
      existingFiles: ["day4-halifax.830fb332.webp", "artwork_manifest.json"],
      existingManifest: {
        bundle_version: "2026.08.13.1",
        entries: {
          "day4-halifax": {
            file: "day4-halifax.830fb332.webp",
            w: 1080,
            h: 720,
            sha256: "830fb332307be40f9f6b2560024d0c097effd0d12b7c286a006877f4bd455168",
          },
        },
      },
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, true, plan.issues && plan.issues.join("; "))
    assert.deepEqual(plan.remove, [])
    assert.equal(plan.writes.length, 0)
    assert.equal(
      plan.manifest.entries["day4-halifax"].file,
      "day4-halifax.830fb332.webp"
    )
  })

  it("refuses to drop a live key the existing manifest still names (error)", () => {
    const plan = planExport({
      approved: [],
      published: [
        {
          id: "p1",
          status: "published",
          subject_key: "days:canada/halifax",
          role: "postcard",
          bundle_key: "day4-halifax",
        },
      ],
      existingFiles: [],
      existingManifest: {
        entries: {
          "day4-halifax": { file: "day4-halifax.830fb332.webp", w: 1080, h: 720 },
        },
      },
      fixtureKeys: ["day4-halifax"],
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, false)
    assert.ok(plan.issues.some((i) => /day4-halifax/.test(i)), plan.issues.join("; "))
  })

  it("two occasions of one kind share one file (edge)", () => {
    const rows = [
      {
        id: "d1",
        subject_key: "occasions:dinner",
        role: "card",
        image_sha256: "1122334455667788",
        width: 720,
        height: 540,
        updated: "2026-08-13 10:00:00",
        bundle_key: "occ-dinner",
      },
      {
        id: "d2",
        subject_key: "occasions:dinner",
        role: "card",
        image_sha256: "1122334455667788",
        width: 720,
        height: 540,
        updated: "2026-08-13 09:00:00",
        bundle_key: "occ-dinner",
      },
    ]
    const plan = planExport({ approved: rows, existingFiles: [], todayUtc: "2026-08-13" })
    assert.equal(Object.keys(plan.manifest.entries).length, 1)
    assert.ok(plan.manifest.entries["occ-dinner"])
    assert.equal(plan.supersede.length, 1)
    assert.equal(plan.supersede[0].id, "d2")
  })

  it("a row in review is not exported (edge)", () => {
    const plan = planExport({
      approved: [],
      review: [{ id: "r1", status: "review" }],
      existingFiles: [],
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.writes.length, 0)
    assert.equal(plan.reviewSkipped, 1)
  })

  it("a stale file with no manifest entry is removed and reported (edge)", () => {
    const plan = planExport({
      approved,
      existingFiles: ["stale.deadbeef.webp"],
      todayUtc: "2026-08-13",
    })
    assert.ok(plan.remove.includes("stale.deadbeef.webp"))
    const dir = mkdtempSync(join(tmpdir(), "tp-export-stale-"))
    try {
      writeFileSync(join(dir, "stale.deadbeef.webp"), "x")
      plan.writes[0].file = deliverName("day4-halifax", approved[0].image_sha256)
      plan.manifest.entries["day4-halifax"].file = plan.writes[0].file
      const result = applyExport(plan, dir, (dest, item) => {
        writeFileSync(join(dest, item.file), "img")
      })
      assert.equal(result.ok, true)
      assert.equal(result.removed, 1)
      assert.equal(existsSync(join(dir, "stale.deadbeef.webp")), false)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("a ghost manifest key with no live row is dropped (edge)", () => {
    const plan = planExport({
      approved: [],
      published: [],
      existingFiles: [],
      existingManifest: {
        entries: { ghost: { file: "ghost.webp", w: 1, h: 1, sha256: "00" } },
      },
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, true, plan.issues && plan.issues.join("; "))
    assert.equal(plan.manifest.entries.ghost, undefined)
  })

  it("no approved rows is a clean empty entries table (boundary)", () => {
    const plan = planExport({
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, true)
    assert.deepEqual(plan.manifest.entries, {})
    assert.equal(plan.writes.length, 0)
  })

  it("a missing on-disk file is ok when the approved row replaces that key (edge)", () => {
    const plan = planExport({
      approved: [
        {
          id: "a1",
          subject_key: "days:canada/halifax",
          role: "postcard",
          image_sha256: "aabbccddeeff0011",
          width: 1080,
          height: 720,
          updated: "2026-08-13 12:00:00",
          bundle_key: "day4-halifax",
        },
      ],
      existingFiles: ["kept.webp"],
      existingManifest: {
        entries: {
          "day4-halifax": { file: "old-halifax.webp" },
          kept: { file: "kept.webp" },
          empty: null,
          nofile: { w: 1 },
        },
      },
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, true, plan.issues && plan.issues.join("; "))
  })
})

describe("applyExport writes the manifest", () => {
  it("one approved row writes matching sha256 (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-write-"))
    try {
      const bytes = Buffer.from("halifax-postcard")
      const sha = sha256Bytes(bytes)
      const plan = planExport({
        approved: [
          {
            id: "a1",
            subject_key: "days:canada/halifax",
            role: "postcard",
            image_sha256: sha,
            width: 1080,
            height: 720,
            updated: "2026-08-13 12:00:00",
            bundle_key: "day4-halifax",
          },
        ],
        existingFiles: [],
        todayUtc: "2026-08-13",
      })
      const file = deliverName("day4-halifax", sha)
      plan.writes[0].file = file
      plan.manifest.entries["day4-halifax"].file = file
      const result = applyExport(plan, dir, (dest, item) => {
        writeFileSync(join(dest, item.file), bytes)
      })
      assert.equal(result.ok, true)
      const man = JSON.parse(readFileSync(join(dir, "artwork_manifest.json"), "utf8"))
      assert.equal(man.entries["day4-halifax"].sha256, sha)
      assert.equal(man.entries["day4-halifax"].file, deliverName("day4-halifax", sha))
      assert.equal(existsSync(join(dir, man.entries["day4-halifax"].file)), true)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("pickPublishSet", () => {
  it("empty list is empty", () => {
    const out = pickPublishSet([])
    assert.deepEqual(out.publish, [])
    assert.deepEqual(out.supersede, [])
  })

  it("sorts by created when updated is absent (edge)", () => {
    const out = pickPublishSet([
      { id: "old", subject_key: "k", role: "postcard", created: "2026-08-12" },
      { id: "new", subject_key: "k", role: "postcard", created: "2026-08-13" },
    ])
    assert.equal(out.publish[0].id, "new")
    assert.equal(out.supersede[0].id, "old")
  })

  it("treats missing updated and created as empty (boundary)", () => {
    const out = pickPublishSet([
      { id: "a", subject_key: "k", role: "postcard" },
    ])
    assert.equal(out.publish.length, 1)
    assert.deepEqual(out.supersede, [])
  })
})

describe("export remaining branches", () => {
  it("approved row without sha256 is named (error)", () => {
    const plan = planExport({
      approved: [
        {
          id: "nosh",
          subject_key: "days:canada/halifax",
          role: "postcard",
          updated: "2026-08-13 12:00:00",
        },
      ],
      existingFiles: [],
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, false)
    assert.ok(plan.issues.some((i) => /nosh/.test(i)))
  })

  it("deriveBundleKey fills the key when bundle_key is absent (edge)", () => {
    const plan = planExport({
      approved: [
        {
          id: "a1",
          subject_key: "days:canada/halifax",
          role: "postcard",
          image_sha256: "aabbccddeeff0011",
          width: 1080,
          height: 720,
          updated: "2026-08-13 12:00:00",
          date: "2026-09-29",
          port_name: "Halifax",
          trip_start: "2026-09-26",
        },
      ],
      existingFiles: [],
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, true)
    assert.ok(plan.manifest.entries["day4-halifax"])
    const bare = planExport({
      approved: [
        {
          id: "a2",
          subject_key: "",
          role: "postcard",
          image_sha256: "aabbccddeeff0011",
          updated: "2026-08-13 12:00:00",
        },
      ],
      todayUtc: "2026-08-13",
    })
    assert.ok(bare.manifest.entries.artwork)
  })

  it("nextBundleVersion treats a non-numeric suffix as .1 (edge)", () => {
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.13.x" }, "2026-08-13"),
      "2026.08.13.1"
    )
    const generated = nextBundleVersion(null)
    assert.match(generated, /^\d{4}\.\d{2}\.\d{2}\.1$/)
  })
})

describe("runExport orchestrator", () => {
  const approved = [
    {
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
    },
  ]

  function fakePb(rows, updates) {
    return {
      collection() {
        return {
          getFullList: async ({ filter } = {}) => {
            const list = rows || []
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
            updates.push({ id, patch })
            const row = rows.find((r) => r.id === id)
            if (row) Object.assign(row, patch)
            return { id, ...patch }
          },
        }
      },
    }
  }

  it("dry-run with fake pb rows does not write (expected)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-dry-"))
    const updates = []
    try {
      const result = await runExport({
        pb: fakePb(approved.map((r) => ({ ...r })), updates),
        destDir: dir,
        dryRun: true,
        todayUtc: "2026-08-13",
        downloadImage: async () => {
          throw new Error("dry-run must not download")
        },
      })
      assert.equal(result.ok, true)
      assert.equal(result.dryRun, true)
      assert.equal(result.published, 1)
      assert.equal(existsSync(join(dir, "artwork_manifest.json")), false)
      assert.equal(updates.length, 0)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("apply path marks published (expected)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-apply-"))
    const updates = []
    const rows = approved.map((r) => ({ ...r }))
    try {
      const bytes = Buffer.from("halifax-postcard")
      const result = await runExport({
        pb: fakePb(rows, updates),
        destDir: dir,
        dryRun: false,
        todayUtc: "2026-08-13",
        downloadImage: async () => bytes,
        convertImage: async (buf) => buf,
      })
      assert.equal(result.ok, true)
      assert.equal(result.published, 1)
      assert.ok(updates.some((u) => u.id === "a1" && u.patch.status === "published"))
      assert.equal(existsSync(join(dir, "artwork_manifest.json")), true)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("runExport names a failed plan and does not write (error)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-bad-"))
    const updates = []
    try {
      const result = await runExport({
        pb: fakePb(
          [
            {
              id: "nosh",
              status: "approved",
              subject_key: "days:canada/halifax",
              role: "postcard",
              updated: "2026-08-13 12:00:00",
            },
          ],
          updates
        ),
        destDir: dir,
        todayUtc: "2026-08-13",
        downloadImage: async () => Buffer.from("x"),
      })
      assert.equal(result.ok, false)
      assert.ok(result.issues.some((i) => /nosh/.test(i)))
      assert.equal(updates.length, 0)
      assert.equal(existsSync(join(dir, "artwork_manifest.json")), false)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("runExport uses an injected writer (edge)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-writer-"))
    const updates = []
    let wrote = 0
    try {
      const result = await runExport({
        pb: fakePb(approved.map((r) => ({ ...r })), updates),
        destDir: dir,
        todayUtc: "2026-08-13",
        downloadImage: async () => Buffer.from("raw"),
        convertImage: async (buf) => buf,
        writer: () => {
          wrote += 1
        },
      })
      assert.equal(result.ok, true)
      assert.equal(wrote, 1)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("missing convertImage does not write files and returns a hard error (error)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-noconv-"))
    const updates = []
    try {
      const result = await runExport({
        pb: fakePb(approved.map((r) => ({ ...r })), updates),
        destDir: dir,
        todayUtc: "2026-08-13",
        downloadImage: async () => Buffer.from("raw"),
      })
      assert.equal(result.ok, false)
      assert.ok(
        result.issues.some((i) => /convertImage/.test(i)),
        (result.issues || []).join("; ")
      )
      assert.equal(existsSync(join(dir, "artwork_manifest.json")), false)
      assert.equal(updates.length, 0)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("runExport calls convertImage when provided (edge)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-conv-"))
    const updates = []
    let converted = 0
    try {
      const result = await runExport({
        pb: fakePb(approved.map((r) => ({ ...r })), updates),
        destDir: dir,
        todayUtc: "2026-08-13",
        downloadImage: async () => Buffer.from("raw"),
        convertImage: async (bytes) => {
          converted += 1
          return Buffer.concat([bytes, Buffer.from("-webp")])
        },
      })
      assert.equal(result.ok, true)
      assert.equal(converted, 1)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("loadFixtureKeys returns empty on missing or invalid JSON (error)", () => {
    assert.deepEqual(loadFixtureKeys(join(tmpdir(), "no-such-fixture.json")), [])
    const dir = mkdtempSync(join(tmpdir(), "tp-fix-"))
    try {
      const bad = join(dir, "bad.json")
      writeFileSync(bad, "{not json")
      assert.deepEqual(loadFixtureKeys(bad), [])
      const empty = join(dir, "empty.json")
      writeFileSync(empty, "{}")
      assert.deepEqual(loadFixtureKeys(empty), [])
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("listDestFiles and readExistingManifest handle missing and bad JSON (boundary)", () => {
    assert.deepEqual(listDestFiles(""), [])
    assert.deepEqual(listDestFiles(join(tmpdir(), "no-such-export-dir")), [])
    assert.equal(readExistingManifest(""), null)
    assert.equal(readExistingManifest(join(tmpdir(), "no-such-export-dir")), null)
    const dir = mkdtempSync(join(tmpdir(), "tp-export-man-"))
    try {
      writeFileSync(join(dir, "artwork_manifest.json"), "{not json")
      assert.equal(readExistingManifest(dir), null)
      writeFileSync(join(dir, "artwork_manifest.json"), '{"bundle_version":"1"}')
      assert.equal(readExistingManifest(dir).bundle_version, "1")
      assert.ok(listDestFiles(dir).includes("artwork_manifest.json"))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("deliverSizeFor uses the role recipe (expected)", () => {
    assert.deepEqual(deliverSizeFor("postcard"), { width: 1080, height: 720 })
    assert.deepEqual(deliverSizeFor("card"), { width: 720, height: 540 })
    assert.throws(() => deliverSizeFor("nope"), /unknown role: nope/)
  })

  it("unknown role fails the plan by name (error)", () => {
    const plan = planExport({
      approved: [
        {
          id: "a1",
          subject_key: "days:canada/halifax",
          role: "banner",
          status: "approved",
          image_sha256: "aabbccddeeff0011",
          bundle_key: "day4-halifax",
          updated: "2026-08-13 12:00:00",
        },
      ],
      existingFiles: [],
      todayUtc: "2026-08-13",
    })
    assert.equal(plan.ok, false)
    assert.ok(plan.issues.some((i) => /banner/.test(i)), plan.issues.join("; "))
  })

  it("downloadArtworkImage fetches bytes and names errors (error)", async () => {
    const pb = {
      files: { getURL: () => "http://pb.test/img" },
      authStore: { token: "tok" },
    }
    const buf = await downloadArtworkImage(
      pb,
      { id: "a1", image: "x.png" },
      async (url, opts) => {
        assert.equal(url, "http://pb.test/img")
        assert.equal(opts.headers.Authorization, "tok")
        return {
          ok: true,
          arrayBuffer: async () => Uint8Array.from([9, 8]).buffer,
        }
      }
    )
    assert.equal(buf[0], 9)
    await assert.rejects(
      () => downloadArtworkImage(pb, { id: "a2" }, async () => ({ ok: true })),
      /no image/
    )
    await assert.rejects(
      () =>
        downloadArtworkImage(pb, { id: "a3", image: "x.png" }, async () => ({
          ok: false,
          status: 404,
        })),
      /download failed 404/
    )
    const noAuth = await downloadArtworkImage(
      { files: { getURL: () => "http://pb.test/img" } },
      { id: "a4", image: "x.png" },
      async (_url, opts) => {
        assert.equal(opts.headers.Authorization, undefined)
        return {
          ok: true,
          arrayBuffer: async () => Uint8Array.from([1]).buffer,
        }
      }
    )
    assert.equal(noAuth[0], 1)
  })

  it("runExport uses an injected existingManifest and default download (edge)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-man-"))
    const updates = []
    const prevFetch = globalThis.fetch
    globalThis.fetch = async () => ({
      ok: true,
      arrayBuffer: async () => Uint8Array.from([7, 8]).buffer,
    })
    try {
      const pb = {
        ...fakePb(approved.map((r) => ({ ...r })), updates),
        files: { getURL: () => "http://pb.test/img" },
      }
      const result = await runExport({
        pb,
        destDir: dir,
        todayUtc: "2026-08-13",
        existingManifest: { bundle_version: "2026.08.13.1", entries: {} },
        existingFiles: [],
        convertImage: async (buf) => buf,
      })
      assert.equal(result.ok, true)
      assert.equal(result.published, 1)
      assert.equal(result.plan.manifest.bundle_version, "2026.08.13.2")
    } finally {
      globalThis.fetch = prevFetch
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("apply path publishes the newest approved and supersedes the published row (edge)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-super-"))
    const updates = []
    const rows = [
      { ...approved[0], id: "old", status: "published", updated: "2026-08-12 10:00:00" },
      { ...approved[0], id: "new", status: "approved", updated: "2026-08-13 10:00:00" },
    ]
    try {
      const result = await runExport({
        pb: fakePb(rows, updates),
        destDir: dir,
        todayUtc: "2026-08-13",
        downloadImage: async () => Buffer.from("img"),
        convertImage: async (buf) => buf,
      })
      assert.equal(result.ok, true)
      assert.ok(updates.some((u) => u.id === "new" && u.patch.status === "published"))
      assert.ok(updates.some((u) => u.id === "old" && u.patch.status === "superseded"))
      assert.equal(result.superseded, 1)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("second export after publish keeps the on-disk file (expected)", async () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-run-keep-"))
    const updates = []
    const rows = [
      {
        ...approved[0],
        status: "published",
        image_sha256: "renderhashxxxxxxxx",
      },
    ]
    const file = "day4-halifax.830fb332.webp"
    try {
      writeFileSync(join(dir, file), "keep-me")
      writeFileSync(
        join(dir, "artwork_manifest.json"),
        JSON.stringify({
          bundle_version: "2026.08.13.1",
          entries: {
            "day4-halifax": {
              file,
              w: 1080,
              h: 720,
              sha256: "830fb332307be40f9f6b2560024d0c097effd0d12b7c286a006877f4bd455168",
            },
          },
        })
      )
      const result = await runExport({
        pb: fakePb(rows, updates),
        destDir: dir,
        todayUtc: "2026-08-13",
        downloadImage: async () => {
          throw new Error("must not re-download a published file")
        },
      })
      assert.equal(result.ok, true, (result.issues || []).join("; "))
      assert.equal(result.published, 0)
      assert.equal(existsSync(join(dir, file)), true)
      assert.equal(readFileSync(join(dir, file), "utf8"), "keep-me")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("applyExport remaining", () => {
  it("applyExport refuses a failed plan and skips a missing stale file (error)", () => {
    const bad = applyExport({ ok: false, issues: ["nope"] }, "/tmp", null)
    assert.equal(bad.ok, false)
    const dir = mkdtempSync(join(tmpdir(), "tp-export-nofile-"))
    try {
      const plan = planExport({
        approved: [
          {
            id: "a1",
            subject_key: "days:x/y",
            role: "postcard",
            image_sha256: "1122334455667788",
            bundle_key: "k",
            updated: "2026-08-13 12:00:00",
          },
        ],
        existingFiles: ["gone.webp"],
        todayUtc: "2026-08-13",
      })
      const result = applyExport(plan, dir, null)
      assert.equal(result.ok, true)
      assert.equal(existsSync(join(dir, "artwork_manifest.json")), true)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})
