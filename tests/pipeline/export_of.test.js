/**
 * EXPORT_OF classification and mandatory --scope (TDD-01 step 2.6).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { createRequire } from "node:module"
import {
  existsSync,
  mkdtempSync,
  readdirSync,
  readFileSync,
  rmSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import * as publish from "../../tools/pipeline/publish.mjs"
import {
  applyExport,
  planExport,
} from "../../tools/export-artwork-bundle-lib.mjs"
import { resolveArtworkExportCli } from "../../tools/export-artwork-bundle.mjs"
import {
  resolveCaptionExportCli,
  stampExportScope,
} from "../../tools/export-caption-bundle.mjs"
import {
  captionsDestFor,
  generateEscapeCaptions,
} from "../../tools/generate-escape-captions.mjs"
import { exportAfterQueue } from "../../tools/artwork-auto-export.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))

const CLASSES = ["shareable", "scoped-only", "never"]
const PHASE1 = [
  "published_media",
  "invites",
  "backup_targets",
  "album_exclusions",
  "claims",
  "ships",
  "decks",
  "cabins",
]
const NAMED_NEVER = ["media_screen_state"]

function shippedCollections() {
  const dir = join(root, "pb/pb_migrations")
  const names = new Set()
  for (const file of readdirSync(dir).sort()) {
    if (!file.endsWith(".js")) continue
    const text = readFileSync(join(dir, file), "utf8")
    const re =
      /^\s*(?:const \w+ = )?define\(app, users, scopes, "([a-z_]+)", "(T\d)"/gm
    let m
    while ((m = re.exec(text))) names.add(m[1])
  }
  names.add("users")
  names.add("scopes")
  return names
}

function requiredCollections() {
  return new Set([...shippedCollections(), ...PHASE1, ...NAMED_NEVER])
}

function spawnCli(rel, extraArgs) {
  return spawnSync(process.execPath, [join(root, rel), ...(extraArgs || [])], {
    encoding: "utf8",
    timeout: 8000,
    env: { ...process.env, TP_URL: "", TP_ADMIN_EMAIL: "", TP_ADMIN_PASSWORD: "" },
  })
}

function approvedRow(id, scope, extras) {
  return {
    id,
    scope,
    subject_key: "days:canada/halifax",
    role: "postcard",
    status: "approved",
    image_sha256: "aabbccddeeff0011",
    width: 1080,
    height: 720,
    updated: "2026-08-16 12:00:00",
    bundle_key: id,
    ...extras,
  }
}

describe("EXPORT_OF classification (M1)", () => {
  it("every collection carries an EXPORT_OF classification (expected)", () => {
    assert.equal(typeof catalog.EXPORT_OF, "object")
    assert.ok(catalog.EXPORT_OF)
    const missing = []
    const bad = []
    for (const name of [...requiredCollections()].sort()) {
      const cls = catalog.EXPORT_OF[name]
      if (!CLASSES.includes(cls)) missing.push(name + "=" + String(cls))
      if (cls != null && !CLASSES.includes(cls)) bad.push(name + "=" + cls)
    }
    assert.deepEqual(missing, [], "unclassified: " + missing.join(", "))
    assert.deepEqual(bad, [])
  })

  it("an unlisted collection defaults to never (expected)", () => {
    assert.equal(typeof publish.exportClassOf, "function")
    assert.equal(publish.exportClassOf("no_such_collection"), "never")
    assert.equal(publish.exportClassOf(""), "never")
    assert.equal(publish.exportClassOf(null), "never")
  })

  it("places, facts, and sources are shareable (expected)", () => {
    assert.equal(catalog.EXPORT_OF.places, "shareable")
    assert.equal(catalog.EXPORT_OF.facts, "shareable")
    assert.equal(catalog.EXPORT_OF.sources, "shareable")
  })

  it("memories, backup_targets, and media_screen_state are never (expected)", () => {
    assert.equal(catalog.EXPORT_OF.memories, "never")
    assert.equal(catalog.EXPORT_OF.backup_targets, "never")
    assert.equal(catalog.EXPORT_OF.media_screen_state, "never")
  })
})

describe("mandatory --scope (M2)", () => {
  const exporters = [
    "tools/export-artwork-bundle.mjs",
    "tools/export-caption-bundle.mjs",
    "tools/artwork-worker.mjs",
    "tools/generate-escape-captions.mjs",
  ]

  it("an export tool called without --scope exits nonzero (expected)", () => {
    for (const rel of exporters) {
      const src = readFileSync(join(root, rel), "utf8")
      assert.match(
        src,
        /parseScopeFlag|requireScope|--scope is required/,
        rel + " must refuse a missing --scope"
      )
      const r = spawnCli(rel)
      const text = String(r.stderr || "") + String(r.stdout || "")
      assert.notEqual(r.status, 0, rel + " status=" + r.status + " " + text)
      assert.match(text, /--scope/, rel + " must name --scope: " + text)
    }
  })

  it("parseScopeFlag reads --scope and requireScope refuses a blank (expected)", () => {
    assert.equal(typeof publish.parseScopeFlag, "function")
    assert.equal(typeof publish.requireScope, "function")
    assert.equal(publish.parseScopeFlag(["--dry-run", "--scope", "s-a"]), "s-a")
    assert.equal(publish.parseScopeFlag(["--scope=s-b"]), "s-b")
    assert.equal(publish.parseScopeFlag(["--dry-run"]), "")
    assert.equal(publish.parseScopeFlag(null), "")
    assert.equal(publish.parseScopeFlag(["--scope"]), "")
    assert.equal(publish.parseScopeFlag(["--scope", "--dry-run"]), "")
    assert.equal(publish.parseScopeFlag(["--scope="]), "")
    assert.throws(() => publish.requireScope(""), /--scope/)
    assert.throws(() => publish.requireScope(null), /--scope/)
    assert.equal(publish.requireScope("  s-a  "), "s-a")
    assert.equal(
      publish.scopedDestDir(join(root, "client", "assets", "artwork"), "s-a").replaceAll("\\", "/"),
      join(root, "client", "assets", "artwork", "s-a").replaceAll("\\", "/")
    )
    assert.equal(
      publish.scopedManifestPath(join(root, "client", "assets", "captions"), "s-a", "captions_manifest.json").replaceAll("\\", "/"),
      join(root, "client", "assets", "captions", "s-a", "captions_manifest.json").replaceAll("\\", "/")
    )
    const art = resolveArtworkExportCli(["--scope", "s-a", "--dry-run"], root)
    assert.equal(art.scope, "s-a")
    assert.equal(art.dryRun, true)
    assert.match(art.dest.replaceAll("\\", "/"), /artwork\/s-a$/)
    assert.throws(() => resolveArtworkExportCli(["--dry-run"], root), /--scope/)
    const cap = resolveCaptionExportCli(["--scope=s-b", "--from-itinerary"], root)
    assert.equal(cap.fromItinerary, true)
    assert.match(cap.dest.replaceAll("\\", "/"), /captions\/s-b\/captions_manifest\.json$/)
    assert.deepEqual(stampExportScope([{ id: "1" }, { id: "2", scope: "keep" }], "s-b"), [
      { id: "1", scope: "s-b" },
      { id: "2", scope: "keep" },
    ])
    assert.deepEqual(stampExportScope(null, "s-b"), [])
    assert.match(
      captionsDestFor(root, "s-c").replaceAll("\\", "/"),
      /captions\/s-c\/captions_manifest\.json$/
    )
  })
})

describe("one manifest per scope (C17b)", () => {
  it("two scopes produce two manifests rather than one (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-export-of-"))
    try {
      const rowA = approvedRow("day-a", "scope-a", {
        subject_key: "days:canada/halifax",
      })
      const rowB = approvedRow("day-b", "scope-b", {
        subject_key: "days:spain/barcelona",
      })
      const destA = join(dir, "scope-a")
      const destB = join(dir, "scope-b")
      const planA = planExport({
        approved: [rowA, rowB],
        existingFiles: [],
        todayUtc: "2026-08-16",
        scope: "scope-a",
      })
      const planB = planExport({
        approved: [rowA, rowB],
        existingFiles: [],
        todayUtc: "2026-08-16",
        scope: "scope-b",
      })
      assert.equal(planA.ok, true, (planA.issues || []).join("; "))
      assert.equal(planB.ok, true, (planB.issues || []).join("; "))
      applyExport(planA, destA, () => {})
      applyExport(planB, destB, () => {})
      const manA = JSON.parse(
        readFileSync(join(destA, "artwork_manifest.json"), "utf8")
      )
      const manB = JSON.parse(
        readFileSync(join(destB, "artwork_manifest.json"), "utf8")
      )
      assert.ok(manA.entries["day-a"])
      assert.equal(manA.entries["day-b"], undefined)
      assert.ok(manB.entries["day-b"])
      assert.equal(manB.entries["day-a"], undefined)
      assert.equal(existsSync(join(dir, "artwork_manifest.json")), false)
      assert.notEqual(Object.keys(manA.entries).join(","), Object.keys(manB.entries).join(","))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("no Scope A row lands in the Scope B manifest (expected)", () => {
    const rowA = approvedRow("day-a", "scope-a")
    const rowB = approvedRow("day-b", "scope-b", {
      subject_key: "days:spain/barcelona",
    })
    const planB = planExport({
      approved: [rowA, rowB],
      existingFiles: [],
      todayUtc: "2026-08-16",
      scope: "scope-b",
    })
    assert.equal(planB.ok, true, (planB.issues || []).join("; "))
    assert.equal(planB.manifest.entries["day-a"], undefined)
    assert.ok(planB.manifest.entries["day-b"])
    assert.equal(
      (planB.publish || []).some((r) => r.scope === "scope-a"),
      false
    )
  })
})

describe("filterExportRows consults EXPORT_OF", () => {
  it("never rows never ship, scoped-only keeps the named scope, shareable still needs --scope (expected)", () => {
    assert.equal(typeof publish.filterExportRows, "function")
    assert.throws(
      () => publish.filterExportRows([{ id: "1", scope: "s-a" }], { collection: "artworks" }),
      /--scope/
    )
    assert.deepEqual(
      publish.filterExportRows(
        [{ id: "m1", scope: "s-a" }],
        { scope: "s-a", collection: "memories" }
      ),
      []
    )
    const kept = publish.filterExportRows(
      [
        { id: "a", scope: "s-a" },
        { id: "b", scope: "s-b" },
      ],
      { scope: "s-a", collection: "artworks" }
    )
    assert.deepEqual(kept.map((r) => r.id), ["a"])
    const shareable = publish.filterExportRows(
      [{ id: "p1" }, { id: "p2", scope: "s-b" }, { id: "p3", scope: "s-a" }, null],
      { scope: "s-a", collection: "places" }
    )
    assert.deepEqual(shareable.map((r) => r.id), ["p1", "p3"])
    assert.deepEqual(publish.filterExportRows(null, { scope: "s-a", collection: "artworks" }), [])
    assert.equal(publish.exportClassOf("artworks"), "scoped-only")
    assert.equal(
      publish.exportClassOf("places", { EXPORT_OF: { places: "never" } }),
      "never"
    )
    assert.equal(publish.exportClassOf("ghost", { EXPORT_OF: {} }), "never")
    const missing = planExport({ approved: [approvedRow("x", "s-a")], todayUtc: "2026-08-16" })
    assert.equal(missing.ok, false)
    assert.match(String(missing.issues), /--scope/)
  })

  it("exportAfterQueue and generateEscapeCaptions refuse a missing scope (error)", async () => {
    const noScope = await exportAfterQueue({ processed: 1, pb: {} })
    assert.equal(noScope.ok, false)
    assert.match(String(noScope.issues), /--scope/)
    let seenDest = ""
    const dested = await exportAfterQueue({
      processed: 1,
      scope: "s-a",
      pb: {
        collection() {
          return { getFullList: async () => [] }
        },
      },
      runExport: async (opts) => {
        seenDest = opts.destDir
        return { ok: true }
      },
      writeStampedFixture: () => ({}),
    })
    assert.equal(dested.ok, true)
    assert.match(String(seenDest).replaceAll("\\", "/"), /artwork\/s-a$/)
    const gen = await generateEscapeCaptions({ write: false })
    assert.equal(gen.ok, false)
    assert.match(String(gen.error), /--scope/)
  })
})
