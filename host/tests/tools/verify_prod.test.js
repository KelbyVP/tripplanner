/**
 * Phase A.6 production probe: fail closed, read-only, not blocked on live :8091.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { createHash } from "node:crypto"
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
import { createRequire } from "node:module"
import { hasPb, authAdmin } from "../support/index.js"
import {
  UNIQUE_CONCERN_SQL,
  SPECIAL_RULES,
  hashIds,
  parseArgs,
  parseManifest,
  parseSpineRules,
  probeEnv,
  loadExpectedRules,
  hasUniqueConcernIndex,
  compareRules,
  compareCounts,
  defaultConnect,
  snapshotLive,
  runProbe,
  isMainModule,
  runCli,
  main,
} from "../../tools/verify-prod.mjs"
import { APPEND_ONLY, growthClass } from "../../tools/lib/append-only.mjs"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const require = createRequire(import.meta.url)
const { RULES } = require(join(root, "host/pb_hooks/collection_rules.js"))
const mjsPath = join(root, "host/tools/verify-prod.mjs")
const ps1Path = join(root, "host/tools/verify-prod.ps1")
const emptyHash = createHash("sha256").update("", "utf8").digest("hex")

function makePb({ collections = [], records = {}, throwCollections, throwRecords } = {}) {
  const writes = { create: [], update: [], delete: [] }
  return {
    writes,
    collections: {
      async getFullList() {
        if (throwCollections) throw throwCollections
        return collections
      },
    },
    collection(name) {
      return {
        async getFullList() {
          if (throwRecords && throwRecords[name]) throw throwRecords[name]
          return (records[name] || []).slice()
        },
        async create(row) {
          writes.create.push({ name, row })
          throw new Error("canary write")
        },
        async update(id, data) {
          writes.update.push({ name, id, data })
          throw new Error("canary write")
        },
        async delete(id) {
          writes.delete.push({ name, id })
          throw new Error("canary write")
        },
      }
    },
  }
}

function ruled(name, rules, extra = {}) {
  return {
    name,
    type: extra.type || "base",
    indexes: extra.indexes || [],
    listRule: rules.listRule,
    viewRule: rules.viewRule,
    createRule: rules.createRule,
    updateRule: rules.updateRule,
    deleteRule: rules.deleteRule,
  }
}

function emptyManifest(names) {
  const collections = {}
  for (const name of names) {
    collections[name] = { count: 0, ids_sha256: emptyHash }
  }
  return { collections }
}

function matchingWorld() {
  const expected = loadExpectedRules(root)
  const collections = Object.entries(expected).map(([name, rules]) =>
    ruled(name, rules, {
      type: name === "users" ? "auth" : "base",
      indexes:
        name === "tasks"
          ? [UNIQUE_CONCERN_SQL]
          : [],
    })
  )
  const records = {}
  for (const name of Object.keys(expected)) records[name] = []
  return {
    expected,
    collections,
    records,
    manifest: emptyManifest(Object.keys(expected)),
  }
}

const envOk = {
  TP_URL: "http://127.0.0.1:18091",
  TP_ADMIN_EMAIL: "admin@tripplanner.test",
  TP_ADMIN_PASSWORD: "AdminPass-TripPlanner-01!",
  TP_CONTENT_MANIFEST: "C:\\tmp\\manifest.json",
}

describe("verify-prod pure helpers", () => {
  it("hashIds is sha256 of sorted ids joined by newline (expected)", () => {
    assert.equal(hashIds(null), emptyHash)
    assert.equal(hashIds([]), emptyHash)
    assert.equal(hashIds(["b", "a"]), hashIds(["a", "b"]))
    assert.equal(
      hashIds(["b", "a"]),
      createHash("sha256").update("a\nb", "utf8").digest("hex")
    )
    assert.notEqual(hashIds(["a"]), hashIds(["a", "b"]))
  })

  it("parseManifest accepts an object keyed by collection (expected)", () => {
    const parsed = parseManifest({
      generated: "2026-08-21",
      collections: {
        trips: { count: 1, ids_sha256: emptyHash },
      },
    })
    assert.equal(parsed.collections.trips.count, 1)
    assert.equal(parsed.collections.trips.ids_sha256, emptyHash)
  })

  it("parseManifest accepts a JSON string and an array form (edge)", () => {
    const hex = "a".repeat(64)
    const parsed = parseManifest(
      JSON.stringify({
        collections: [{ name: "days", count: 0, ids_sha256: hex.toUpperCase() }],
      })
    )
    assert.equal(parsed.collections.days.count, 0)
    assert.equal(parsed.collections.days.ids_sha256, hex)
  })

  it("parseManifest refuses missing collections, bad count, and short hash (error)", () => {
    assert.throws(() => parseManifest({}), /collections/)
    assert.throws(() => parseManifest("{"), /JSON|manifest|Collections/)
    assert.throws(() => parseManifest({ collections: [] }), /no collections/)
    assert.throws(
      () => parseManifest({ collections: { trips: { count: 1 } } }),
      /ids_sha256/
    )
    assert.throws(
      () =>
        parseManifest({
          collections: { trips: { count: -1, ids_sha256: emptyHash } },
        }),
      /count/
    )
    assert.throws(
      () =>
        parseManifest({
          collections: { trips: { count: 1.5, ids_sha256: emptyHash } },
        }),
      /count/
    )
    assert.throws(
      () =>
        parseManifest({
          collections: { trips: { count: 0, ids_sha256: "nope" } },
        }),
      /ids_sha256/
    )
    assert.throws(
      () =>
        parseManifest(
          JSON.stringify({
            collections: { trips: { count: 0, ids_sha256: "nope" } },
          })
        ),
      /ids_sha256/
    )
    assert.throws(
      () => parseManifest({ collections: [{ count: 0, ids_sha256: emptyHash }] }),
      /name/
    )
    assert.throws(() => parseManifest({ collections: "trips" }), /object or array/)
    assert.throws(() => parseManifest({ collections: { trips: null } }), /invalid/)
    assert.throws(() => parseManifest({ collections: {} }), /no collections/)
    assert.throws(() => parseManifest(null), /collections missing/)
  })

  it("parseManifest accepts a depth-2 markdown table (expected)", () => {
    const md = [
      "# Phase A depth 2 — content manifest — 2026-08-21",
      "",
      "## Collections",
      "",
      "| Collection | Rows | ids sha256 |",
      "|---|---|---|",
      "| trips | 1 | `" + emptyHash + "` |",
      "| days | 0 | " + emptyHash.toUpperCase() + " |",
      "",
    ].join("\n")
    const parsed = parseManifest(md)
    assert.equal(parsed.collections.trips.count, 1)
    assert.equal(parsed.collections.trips.ids_sha256, emptyHash)
    assert.equal(parsed.collections.days.count, 0)
    assert.equal(parsed.collections.days.ids_sha256, emptyHash)
  })

  it("parseManifest refuses a truncated or garbage depth-2 table (error)", () => {
    assert.throws(
      () =>
        parseManifest(
          [
            "# Phase A depth 2 — content manifest — 2026-08-21",
            "",
            "## Collections",
            "",
            "| Collection | Rows | ids sha256 |",
            "|---|---|---|",
          ].join("\n")
        ),
      /Collections|unreadable|manifest/
    )
    assert.throws(
      () =>
        parseManifest(
          [
            "# Phase A depth 2 — content manifest — 2026-08-21",
            "",
            "## Collections",
            "",
            "| Collection | Rows | ids sha256 |",
            "|---|---|---|",
            "| trips | 1 | not-a-hash |",
          ].join("\n")
        ),
      /ids_sha256|sha256/
    )
    assert.throws(
      () =>
        parseManifest(
          [
            "# Phase A depth 2 — content manifest — 2026-08-21",
            "",
            "## Collections",
            "",
            "| Collection | Rows | ids sha256 |",
            "|---|---|---|",
            "| trips | -1 | " + emptyHash + " |",
          ].join("\n")
        ),
      /count|integer|rows/
    )
  })

  it("parseManifest accepts a depth-3 markdown table (expected)", () => {
    const md = [
      "# Phase A depth 3 - content manifest - 2026-08-23",
      "",
      "Dated production content snapshot taken immediately after the `012_autodate` migration.",
      "",
      "| Collection | Rows | ids sha256 |",
      "|---|---|---|",
      "| trips | 1 | `" + emptyHash + "` |",
      "| days | 0 | " + emptyHash.toUpperCase() + " |",
      "| captions | 0 | " + emptyHash + " |",
      "",
    ].join("\n")
    const parsed = parseManifest(md)
    assert.equal(parsed.collections.trips.count, 1)
    assert.equal(parsed.collections.trips.ids_sha256, emptyHash)
    assert.equal(parsed.collections.days.count, 0)
    assert.equal(parsed.collections.captions.count, 0)
  })

  it("parseArgs reads known flags and ignores a dangling flag (edge)", () => {
    const parsed = parseArgs([
      "node",
      "verify-prod.mjs",
      "--manifest",
      "m.json",
      "--url",
      "http://127.0.0.1:8091",
      "--email",
      "a@b.c",
      "--password",
      "secret",
      "--unknown",
      "--manifest",
    ])
    assert.equal(parsed.manifestPath, "m.json")
    assert.equal(parsed.url, "http://127.0.0.1:8091")
    assert.equal(parsed.email, "a@b.c")
    assert.equal(parsed.password, "secret")
  })

  it("probeEnv fails closed on missing url, creds, manifest, and port 8090 (error)", () => {
    const missingUrl = probeEnv({ ...envOk, TP_URL: "" }, {})
    assert.equal(missingUrl.ok, false)
    assert.match(missingUrl.error, /TP_URL/)
    const missingCreds = probeEnv(
      { ...envOk, TP_ADMIN_EMAIL: "", TP_ADMIN_PASSWORD: "" },
      {}
    )
    assert.equal(missingCreds.ok, false)
    assert.match(missingCreds.error, /TP_ADMIN/)
    const missingManifest = probeEnv({ ...envOk, TP_CONTENT_MANIFEST: "" }, {})
    assert.equal(missingManifest.ok, false)
    assert.match(missingManifest.error, /manifest/)
    const ht = probeEnv({ ...envOk, TP_URL: "http://127.0.0.1:8090" }, {})
    assert.equal(ht.ok, false)
    assert.match(ht.error, /8090/)
    const ok = probeEnv(envOk, { url: "http://127.0.0.1:8091", manifestPath: "x.json" })
    assert.equal(ok.ok, true)
    assert.equal(ok.url, "http://127.0.0.1:8091")
    assert.equal(ok.manifestPath, "x.json")
  })

  it("loadExpectedRules maps define() templates and 001 specials (expected)", () => {
    const expected = loadExpectedRules(root)
    assert.equal(expected.trips.listRule, RULES.T8R.listRule)
    assert.equal(expected.days.listRule, RULES.T8R.listRule)
    assert.equal(expected.artworks.listRule, RULES.T8.listRule)
    assert.equal(expected.artworks.updateRule, RULES.T8.updateRule)
    assert.equal(expected.captions.deleteRule, RULES.T1.deleteRule)
    assert.equal(expected.asset_workers.listRule, null)
    assert.equal(expected.users.createRule, null)
    assert.equal(expected.scopes.deleteRule, SPECIAL_RULES.scopes.deleteRule)
    // Migration 020 MOVED devices to T7 (C12). Reading the template off the
    // `define()` call would still expect T4 here and would pass while the probe
    // held production to the rules it was born with.
    assert.equal(expected.devices.createRule, RULES.T7.createRule)
    assert.equal(expected.devices.listRule, RULES.T7.listRule)
    assert.equal(expected.conflicts.listRule, RULES.T6.listRule)
    assert.equal(expected.places.listRule, null)
    assert.equal(expected.tasks.listRule, RULES.T1.listRule)
    const spine = readFileSync(join(root, "host/pb_migrations/001_access_spine.js"), "utf8")
    const from001 = parseSpineRules(spine)
    assert.deepEqual(expected.users, from001.users)
    assert.deepEqual(expected.scopes, from001.scopes)
    assert.equal(spine.includes(from001.users.listRule), true)
    assert.equal(spine.includes(from001.scopes.deleteRule), true)
    assert.deepEqual(SPECIAL_RULES.users, from001.users)
  })

  it("loadExpectedRules fails closed when the migrations dir is unreadable (error)", () => {
    assert.throws(
      () =>
        loadExpectedRules(root, {
          readdirSync() {
            throw new Error("enoent")
          },
          readFileSync() {
            return ""
          },
        }),
      /unreadable migrations/
    )
    assert.throws(
      () =>
        loadExpectedRules(root, {
          readdirSync() {
            return ["001_access_spine.js", "readme.txt"]
          },
          readFileSync() {
            throw new Error("eacces")
          },
        }),
      /unreadable migrations/
    )
    // A template TEMPLATE_OF names but RULES has no shape for. The migrations
    // are no longer the source of the per-collection template, so this is
    // provoked where the answer now lives.
    const { TEMPLATE_OF } = require(join(root, "host/pb_hooks/collection_rules.js"))
    TEMPLATE_OF.widgets = "T9"
    try {
      assert.throws(() => loadExpectedRules(root), /unknown template T9/)
    } finally {
      delete TEMPLATE_OF.widgets
    }
    assert.throws(
      () =>
        loadExpectedRules(root, {
          readdirSync() {
            return ["002_collections.js"]
          },
          readFileSync() {
            return 'define(app, users, scopes, "trips", "T1", [])'
          },
        }),
      /001 users\/scopes rules missing/
    )
    assert.throws(() => parseSpineRules("migrate((app) => {})"), /001/)
  })

  it("hasUniqueConcernIndex requires the 006 partial unique index (expected/error)", () => {
    assert.equal(hasUniqueConcernIndex([UNIQUE_CONCERN_SQL]), true)
    assert.equal(
      hasUniqueConcernIndex([
        "CREATE UNIQUE INDEX idx_tasks_concern ON tasks (concern_key) WHERE concern_key != \"\"",
      ]),
      true
    )
    assert.equal(hasUniqueConcernIndex(undefined), false)
    assert.equal(hasUniqueConcernIndex([]), false)
    assert.equal(
      hasUniqueConcernIndex(["CREATE INDEX idx_tasks_concern ON tasks (concern_key)"]),
      false
    )
  })

  it("compareRules reports a mismatch and skips system/view collections (error/edge)", () => {
    const expected = loadExpectedRules(root)
    const live = [
      { name: "_superusers", type: "auth", listRule: null },
      { name: "trips_view", type: "view", listRule: "" },
      ruled("trips", { ...expected.trips, listRule: "" }),
    ]
    const errors = compareRules(live, expected)
    assert.ok(errors.some((e) => /trips/.test(e) && /listRule/.test(e)))
    assert.equal(errors.some((e) => /_superusers/.test(e)), false)
    const missing = compareRules([], { trips: expected.trips })
    assert.ok(missing.some((e) => /trips/.test(e) && /missing on server/.test(e)))
    const unknown = compareRules(
      [ruled("widgets", expected.trips)],
      { trips: expected.trips }
    )
    assert.ok(unknown.some((e) => /widgets/.test(e) && /no RULES template/.test(e)))
  })

  it("compareRules treats a RULES collection absent from both server and manifest as expected-missing (expected)", () => {
    const expected = loadExpectedRules(root)
    assert.ok(expected.packing_plans)
    assert.ok(expected.captions)
    const live = Object.entries(expected)
      .filter(([name]) => name !== "packing_plans" && name !== "captions")
      .map(([name, rules]) =>
        ruled(name, rules, { type: name === "users" ? "auth" : "base" })
      )
    const manifest = emptyManifest(
      Object.keys(expected).filter((n) => n !== "packing_plans" && n !== "captions")
    )
    const errors = compareRules(live, expected, manifest)
    assert.equal(errors.some((e) => /packing_plans/.test(e)), false)
    assert.equal(errors.some((e) => /captions/.test(e)), false)
    assert.equal(errors.length, 0)
  })

  it("compareRules still fails when a manifest collection is missing on the server (error)", () => {
    const expected = loadExpectedRules(root)
    const live = [ruled("trips", expected.trips)]
    const manifest = emptyManifest(["trips", "packing_plans"])
    const errors = compareRules(live, expected, manifest)
    assert.ok(errors.some((e) => /packing_plans/.test(e) && /missing on server/.test(e)))
    assert.equal(errors.some((e) => /trips/.test(e)), false)
  })

  it("compareRules still fails when live rules drift (error)", () => {
    const expected = loadExpectedRules(root)
    const live = [ruled("trips", { ...expected.trips, listRule: "" })]
    const manifest = emptyManifest(["trips"])
    const errors = compareRules(live, expected, manifest)
    assert.ok(errors.some((e) => /trips/.test(e) && /listRule/.test(e)))
    assert.equal(errors.some((e) => /packing_plans/.test(e)), false)
    assert.equal(errors.some((e) => /captions/.test(e)), false)
  })

  it("compareCounts reports count, hash, extra, and missing collections (error)", () => {
    const manifest = emptyManifest(["trips"])
    const errors = compareCounts(
      {
        trips: { count: 1, ids_sha256: hashIds(["x"]) },
        days: { count: 0, ids_sha256: emptyHash },
      },
      manifest
    )
    assert.ok(errors.some((e) => /trips/.test(e) && /count/.test(e)))
    assert.ok(errors.some((e) => /days/.test(e) && /manifest/.test(e)))
    const missing = compareCounts({}, emptyManifest(["trips"]))
    assert.ok(missing.some((e) => /trips/.test(e) && /not live/.test(e)))
    const hashOnly = compareCounts(
      { trips: { count: 0, ids_sha256: hashIds(["z"]) } },
      emptyManifest(["trips"])
    )
    assert.ok(hashOnly.some((e) => /ids_sha256/.test(e)))
  })
})

describe("verify-prod runProbe with fakes", () => {
  it("fails closed when env is missing and nothing is injected (error)", async () => {
    const result = await runProbe({
      env: { TP_ADMIN_EMAIL: "a", TP_ADMIN_PASSWORD: "b" },
      args: ["node", "verify-prod.mjs"],
    })
    assert.equal(result.ok, false)
    assert.equal(result.exitCode, 1)
    assert.match(result.errors[0], /TP_URL/)
  })

  it("fails closed on an unreadable manifest file (error)", async () => {
    const result = await runProbe({
      env: envOk,
      args: { manifestPath: join(root, "does-not-exist-manifest.json") },
    })
    assert.equal(result.ok, false)
    assert.match(result.errors[0], /unreadable manifest/)
  })

  it("fails closed on unreachable host (error)", async () => {
    const world = matchingWorld()
    const result = await runProbe({
      env: envOk,
      manifest: world.manifest,
      connect: async () => {
        throw new Error("ECONNREFUSED")
      },
    })
    assert.equal(result.ok, false)
    assert.match(result.errors[0], /unreachable host/)
  })

  it("fails closed when the collection list cannot be read (error)", async () => {
    const world = matchingWorld()
    const pb = makePb({
      throwCollections: new Error("collections down"),
      records: world.records,
    })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.match(result.errors.join("\n"), /collections/)
  })

  it("fails closed on a rule mismatch (error)", async () => {
    const world = matchingWorld()
    const trips = world.collections.find((c) => c.name === "trips")
    trips.listRule = ""
    const pb = makePb({ collections: world.collections, records: world.records })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /listRule/.test(e)))
    assert.equal(pb.writes.create.length, 0)
    assert.equal(pb.writes.update.length, 0)
    assert.equal(pb.writes.delete.length, 0)
  })

  it("fails closed when the 006 unique index is missing (error)", async () => {
    const world = matchingWorld()
    const tasks = world.collections.find((c) => c.name === "tasks")
    tasks.indexes = ["CREATE INDEX idx_tasks_concern ON tasks (concern_key)"]
    const pb = makePb({ collections: world.collections, records: world.records })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /idx_tasks_concern/.test(e)))
  })

  it("fails closed on a count mismatch (error)", async () => {
    const world = matchingWorld()
    world.records.trips = [{ id: "trip1" }]
    const pb = makePb({ collections: world.collections, records: world.records })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /trips/.test(e) && /count/.test(e)))
  })

  it("snapshotLive hashes sorted ids without writing (expected)", async () => {
    const world = matchingWorld()
    world.records.trips = [{ id: "b" }, { id: "a" }]
    const pb = makePb({ collections: world.collections, records: world.records })
    const snap = await snapshotLive(pb, root)
    assert.equal(snap.manifest.collections.trips.count, 2)
    assert.equal(snap.manifest.collections.trips.ids_sha256, hashIds(["b", "a"]))
    assert.equal(pb.writes.create.length, 0)
  })

  it("passes when rules, counts, and the unique index match (expected)", async () => {
    const world = matchingWorld()
    world.records.days = [{ id: "d2" }, { id: "d1" }]
    world.manifest.collections.days = {
      count: 2,
      ids_sha256: hashIds(["d2", "d1"]),
    }
    const pb = makePb({ collections: world.collections, records: world.records })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
    assert.equal(result.exitCode, 0)
    assert.match(result.line, /PASS/)
    const md = [
      "# Phase A depth 2 — content manifest — 2026-08-21",
      "",
      "## Collections",
      "",
      "| Collection | Rows | ids sha256 |",
      "|---|---|---|",
      ...Object.entries(world.manifest.collections).map(
        ([name, row]) =>
          "| " + name + " | " + row.count + " | `" + row.ids_sha256 + "` |"
      ),
      "",
    ].join("\n")
    const fromMd = await runProbe({ pb, manifest: md, root })
    assert.equal(fromMd.ok, true, fromMd.errors && fromMd.errors.join("; "))
    assert.equal(pb.writes.create.length, 0)
    assert.equal(pb.writes.update.length, 0)
    assert.equal(pb.writes.delete.length, 0)
  })

  it("passes when packing_plans and captions are absent from both server and manifest (expected)", async () => {
    const world = matchingWorld()
    assert.ok(world.expected.packing_plans)
    assert.ok(world.expected.captions)
    world.collections = world.collections.filter(
      (c) => c.name !== "packing_plans" && c.name !== "captions"
    )
    delete world.records.packing_plans
    delete world.records.captions
    delete world.manifest.collections.packing_plans
    delete world.manifest.collections.captions
    const pb = makePb({ collections: world.collections, records: world.records })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
    assert.equal(result.exitCode, 0)
    assert.match(result.line, /PASS/)
  })

  it("fails when a manifest collection is missing on the server (error)", async () => {
    const world = matchingWorld()
    world.collections = world.collections.filter((c) => c.name !== "trips")
    delete world.records.trips
    const pb = makePb({ collections: world.collections, records: world.records })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.ok(
      result.errors.some(
        (e) => /trips/.test(e) && (/missing on server/.test(e) || /not live/.test(e))
      )
    )
  })

  it("defaultConnect forwards to the injected admin login (edge)", async () => {
    const seen = []
    const pb = await defaultConnect(
      { url: "http://x", email: "a@b.c", password: "p" },
      async (env) => {
        seen.push(env)
        return { ok: true }
      }
    )
    assert.equal(pb.ok, true)
    assert.equal(seen[0].TP_URL, "http://x")
    assert.equal(seen[0].TP_ADMIN_EMAIL, "a@b.c")
  })

  it("uses defaultConnect when no client is injected (edge)", async () => {
    const world = matchingWorld()
    const pb = makePb({ collections: world.collections, records: world.records })
    const result = await runProbe({
      env: envOk,
      manifest: world.manifest,
      root,
      adminConnect: async () => pb,
    })
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
  })

  it("fails closed when the live collection list is empty (error)", async () => {
    const world = matchingWorld()
    const pb = makePb({ collections: [], records: {} })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.match(result.errors[0], /empty/)
  })

  it("fails closed when a row has no id (error)", async () => {
    const world = matchingWorld()
    world.records.trips = [{}]
    const pb = makePb({ collections: world.collections, records: world.records })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.match(result.errors.join("\n"), /missing id/)
  })

  it("fails closed when a collection page cannot be read (error)", async () => {
    const world = matchingWorld()
    const pb = makePb({
      collections: world.collections,
      records: world.records,
      throwRecords: { trips: new Error("trips down") },
    })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.match(result.errors.join("\n"), /trips/)
  })

  it("fails closed when tasks is missing or migrations cannot be read (error)", async () => {
    const world = matchingWorld()
    const noTasks = world.collections.filter((c) => c.name !== "tasks")
    const pb = makePb({ collections: noTasks, records: world.records })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /tasks/.test(e)))
    const boom = await runProbe({
      pb: makePb({ collections: world.collections, records: world.records }),
      manifest: world.manifest,
      root,
      io: {
        readdirSync() {
          throw new Error("enoent")
        },
        readFileSync() {
          return ""
        },
      },
    })
    assert.equal(boom.ok, false)
    assert.match(boom.errors[0], /unreadable migrations/)
    const noApi = await runProbe({
      pb: {},
      manifest: world.manifest,
      root,
    })
    assert.equal(noApi.ok, false)
    assert.match(noApi.errors[0], /collections/)
  })
})

describe("verify-prod CLI seams", () => {
  it("isMainModule and runCli stay inert when this file is not the entry (boundary)", () => {
    assert.equal(isMainModule([], import.meta.url), false)
    assert.equal(isMainModule(["node", "C:\\\\not-verify-prod.mjs"], import.meta.url), false)
    assert.equal(isMainModule(["node", mjsPath]), true)
    runCli(["node", "C:\\\\not-verify-prod.mjs"], async () => ({ ok: true, exitCode: 0 }))
  })

  it("runCli exits 0 on ok and 1 on fail or throw (error)", async () => {
    const codes = []
    const orig = process.exit
    process.exit = (code) => {
      codes.push(code)
    }
    try {
      runCli(["node", mjsPath], async () => ({ ok: true, line: "PASS  x", exitCode: 0 }))
      await new Promise((r) => setTimeout(r, 20))
      runCli(["node", mjsPath], async () => ({ ok: false, errors: ["nope"], exitCode: 1 }))
      await new Promise((r) => setTimeout(r, 20))
      runCli(["node", mjsPath], async () => {
        throw new Error("cli boom")
      })
      await new Promise((r) => setTimeout(r, 20))
      runCli(["node", mjsPath], async () => ({ ok: true }))
      await new Promise((r) => setTimeout(r, 20))
      runCli(["node", mjsPath], async () => ({ ok: false, errors: [] }))
      await new Promise((r) => setTimeout(r, 20))
    } finally {
      process.exit = orig
    }
    assert.ok(codes.includes(0))
    assert.ok(codes.includes(1))
  })

  it("main with missing env fails closed (error)", async () => {
    const result = await main(["node", mjsPath], {
      env: { TP_ADMIN_EMAIL: "a", TP_ADMIN_PASSWORD: "b" },
    })
    assert.equal(result.ok, false)
    assert.match(result.errors[0], /TP_URL/)
  })

  it("the node CLI fails closed as the entry module (error)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-vp-"))
    try {
      const man = join(dir, "m.json")
      writeFileSync(
        man,
        JSON.stringify({
          collections: { trips: { count: 0, ids_sha256: emptyHash } },
        })
      )
      const env = { ...process.env }
      env.TP_URL = "http://127.0.0.1:1"
      env.TP_ADMIN_EMAIL = "a@b.c"
      env.TP_ADMIN_PASSWORD = "p"
      env.TP_CONTENT_MANIFEST = man
      const r = spawnSync(
        process.execPath,
        [mjsPath, "--manifest", man, "--url", "http://127.0.0.1:1"],
        { encoding: "utf8", env, timeout: 15000 }
      )
      assert.notEqual(r.status, 0)
      assert.match((r.stdout || "") + (r.stderr || ""), /unreachable host|FAIL/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("verify-prod.ps1 wrapper", () => {
  it("the probe script exists and is ASCII (expected)", () => {
    assert.equal(existsSync(ps1Path), true)
    const src = readFileSync(ps1Path, "utf8")
    assert.equal(/[^\x00-\x7F]/.test(src), false)
    assert.match(src, /verify-prod\.mjs/)
  })

  it("the wrapper refuses 8090, does not stop 8091, and does not write rows (boundary)", () => {
    const src = readFileSync(ps1Path, "utf8")
    assert.match(src, /refusing Health Tracker port/)
    assert.match(src, /health_tracker_port/)
    assert.doesNotMatch(src, /Stop-Process/)
    assert.doesNotMatch(src, /Stop-ScheduledTask/)
    assert.doesNotMatch(src, /Invoke-RestMethod/)
    const mjs = readFileSync(mjsPath, "utf8")
    assert.match(mjs, /health_tracker_port/)
    assert.doesNotMatch(mjs, /collection\([^)]*\)\s*\.\s*(create|update|delete)\(/)
  })

  it("fails closed when -Url is missing (error)", () => {
    const env = { ...process.env }
    delete env.TP_URL
    delete env.TP_CONTENT_MANIFEST
    delete env.TP_ADMIN_EMAIL
    delete env.TP_ADMIN_PASSWORD
    const r = spawnSync(
      "powershell.exe",
      ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ps1Path],
      { encoding: "utf8", env }
    )
    assert.notEqual(r.status, 0)
    assert.match((r.stdout || "") + (r.stderr || ""), /TP_URL|-Url/)
  })

  it("fails closed when -Url points at port 8090 (error)", () => {
    const env = { ...process.env }
    delete env.TP_CONTENT_MANIFEST
    const r = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        ps1Path,
        "-Url",
        "http://127.0.0.1:8090",
        "-ManifestPath",
        join(root, "package.json"),
        "-AdminEmail",
        "admin@tripplanner.test",
        "-AdminPassword",
        "x",
      ],
      { encoding: "utf8", env }
    )
    assert.notEqual(r.status, 0)
    assert.match((r.stdout || "") + (r.stderr || ""), /8090/)
  })

  it("fails closed on an unreadable manifest path (error)", () => {
    const env = { ...process.env }
    delete env.TP_CONTENT_MANIFEST
    const r = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        ps1Path,
        "-Url",
        "http://127.0.0.1:1",
        "-ManifestPath",
        join(root, "missing-prod-manifest.json"),
        "-AdminEmail",
        "admin@tripplanner.test",
        "-AdminPassword",
        "x",
      ],
      { encoding: "utf8", env }
    )
    assert.notEqual(r.status, 0)
    assert.match((r.stdout || "") + (r.stderr || ""), /manifest/)
  })
})

describe("verify-prod live temp instance", { skip: !hasPb }, () => {
  it("matches a snapshot it just took and does not write rows (expected)", async () => {
    const pb = await authAdmin()
    const snap = await snapshotLive(pb, root)
    const before = snap.manifest.collections.tasks.count
    const result = await runProbe({ pb, manifest: snap.manifest, root })
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
    const after = await snapshotLive(pb, root)
    assert.equal(after.manifest.collections.tasks.count, before)
    assert.equal(
      hasUniqueConcernIndex(
        (snap.cols.find((c) => c.name === "tasks") || {}).indexes
      ),
      true
    )
  })

  it("fails closed when the live snapshot is tampered (error)", async () => {
    const pb = await authAdmin()
    const snap = await snapshotLive(pb, root)
    snap.manifest.collections.tasks = {
      count: snap.manifest.collections.tasks.count + 99,
      ids_sha256: snap.manifest.collections.tasks.ids_sha256,
    }
    const result = await runProbe({ pb, manifest: snap.manifest, root })
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /tasks/.test(e) && /count/.test(e)))
  })
})

// A fake whose getFullList honours `sort: "created,id"`, so the probe's
// oldest-first baseline-prefix read is exercised for real rather than assumed.
function makeGrowthPb({ collections = [], records = {}, throwOnSort } = {}) {
  const calls = []
  return {
    calls,
    collections: {
      async getFullList() {
        return collections
      },
    },
    collection(name) {
      return {
        async getFullList(opts) {
          calls.push({ name, opts: opts || {} })
          const rows = (records[name] || []).slice()
          const sort = opts && opts.sort
          if (!sort) return rows
          if (throwOnSort) throw throwOnSort
          if (sort !== "created,id") throw new Error("unexpected sort " + sort)
          rows.sort((a, b) => {
            const ac = String(a.created || "")
            const bc = String(b.created || "")
            if (ac !== bc) return ac < bc ? -1 : 1
            return String(a.id) < String(b.id) ? -1 : 1
          })
          return rows
        },
      }
    },
  }
}

describe("verify-prod append-only growth class", () => {
  it("compareCounts holds an append-only collection to its baseline prefix, not its total (expected)", () => {
    const baseHash = hashIds(["n1", "n2"])
    const errors = compareCounts(
      {
        notice_log: {
          count: 142,
          ids_sha256: hashIds(["n1", "n2", "n3"]),
          historical: { count: 2, ids_sha256: baseHash },
        },
      },
      {
        collections: {
          notice_log: { count: 2, ids_sha256: baseHash, growth: "append-only" },
        },
      }
    )
    assert.deepEqual(errors, [])
  })

  it("compareCounts fails when an append-only collection loses a baseline row (error)", () => {
    const errors = compareCounts(
      {
        notice_log: {
          count: 141,
          ids_sha256: hashIds(["n2", "n3"]),
          historical: { count: 1, ids_sha256: hashIds(["n2"]) },
        },
      },
      {
        collections: {
          notice_log: {
            count: 2,
            ids_sha256: hashIds(["n1", "n2"]),
            growth: "append-only",
          },
        },
      }
    )
    assert.equal(errors.length, 2)
    assert.ok(errors.every((e) => /notice_log/.test(e)))
    assert.ok(errors.some((e) => /baseline rows 1 != 2/.test(e) && /row deleted/.test(e)))
    assert.ok(
      errors.some((e) => /baseline ids_sha256 mismatch/.test(e) && /row deleted/.test(e))
    )
  })

  it("compareCounts fails when an append-only collection shrinks below its floor (error)", () => {
    const baseHash = hashIds(["n1", "n2"])
    const errors = compareCounts(
      {
        notice_log: {
          count: 1,
          ids_sha256: hashIds(["n1"]),
          historical: { count: 2, ids_sha256: baseHash },
        },
      },
      {
        collections: {
          notice_log: { count: 2, ids_sha256: baseHash, growth: "append-only" },
        },
      }
    )
    assert.equal(errors.length, 1)
    assert.match(errors[0], /notice_log shrank below baseline 1 < 2/)
  })

  it("compareCounts fails when an append-only collection has no baseline-prefix read (error)", () => {
    const baseHash = hashIds(["n1"])
    const errors = compareCounts(
      { notice_log: { count: 5, ids_sha256: hashIds(["n1", "n2"]) } },
      {
        collections: {
          notice_log: { count: 1, ids_sha256: baseHash, growth: "append-only" },
        },
      }
    )
    assert.equal(errors.length, 1)
    assert.match(errors[0], /notice_log append-only but no baseline-prefix read/)
  })

  it("parseManifest reads the Growth column and defaults a 3-column row to pinned (expected)", () => {
    const md = [
      "# Phase A depth 3 - content manifest - 2026-08-23",
      "",
      "## Collections",
      "",
      "| Collection | Rows | ids sha256 | Growth |",
      "|---|---|---|---|",
      "| trips | 1 | `" + emptyHash + "` | pinned |",
      "| notice_log | 0 | `" + emptyHash + "` | append-only |",
      "",
    ].join("\n")
    const parsed = parseManifest(md)
    assert.equal(parsed.collections.trips.growth, "pinned")
    assert.equal(parsed.collections.notice_log.growth, "append-only")

    const legacy = [
      "# Phase A depth 2 - content manifest - 2026-08-21",
      "",
      "## Collections",
      "",
      "| Collection | Rows | ids sha256 |",
      "|---|---|---|",
      "| trips | 1 | `" + emptyHash + "` |",
      "| notice_log | 0 | `" + emptyHash + "` |",
      "",
    ].join("\n")
    const old = parseManifest(legacy)
    assert.equal(old.collections.trips.growth, "pinned")
    assert.equal(old.collections.notice_log.growth, "pinned")
  })

  it("parseManifest refuses a growth class the shared table does not declare (error)", () => {
    assert.throws(
      () =>
        parseManifest({
          collections: {
            trips: { count: 1, ids_sha256: emptyHash, growth: "append-only" },
          },
        }),
      /trips growth append-only disagrees with host\/tools\/lib\/append-only/
    )
    assert.throws(
      () =>
        parseManifest({
          collections: {
            trips: { count: 1, ids_sha256: emptyHash, growth: "whenever" },
          },
        }),
      /growth must be pinned or append-only/
    )
  })

  it("runProbe reads an append-only collection oldest-first and passes when the table grew (expected)", async () => {
    const world = matchingWorld()
    world.records.notice_log = [
      { id: "n2", created: "2026-08-24 00:00:00.000Z" },
      { id: "n1", created: "2026-08-20 00:00:00.000Z" },
    ]
    world.manifest.collections.notice_log = {
      count: 1,
      ids_sha256: hashIds(["n1"]),
      growth: "append-only",
    }
    const pb = makeGrowthPb({
      collections: world.collections,
      records: world.records,
    })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
    const sorted = pb.calls.filter((c) => c.opts && c.opts.sort)
    assert.equal(sorted.length, 1)
    assert.equal(sorted[0].name, "notice_log")
    assert.equal(sorted[0].opts.sort, "created,id")
    assert.match(result.line, /growth 1 append-only/)
  })

  it("runProbe passes when an append-only row lands on the capture day after the capture (edge)", async () => {
    const world = matchingWorld()
    world.records.notice_log = [
      { id: "n1", created: "2026-08-23 10:00:00.000Z" },
      { id: "n2", created: "2026-08-23 18:00:00.000Z" },
    ]
    world.manifest.collections.notice_log = {
      count: 1,
      ids_sha256: hashIds(["n1"]),
      growth: "append-only",
    }
    const pb = makeGrowthPb({
      collections: world.collections,
      records: world.records,
    })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
  })

  it("runProbe still fails when a baseline row is deleted and a newer one replaces it (error)", async () => {
    const world = matchingWorld()
    world.records.notice_log = [
      { id: "n2", created: "2026-08-23 18:00:00.000Z" },
      { id: "n3", created: "2026-08-24 09:00:00.000Z" },
    ]
    world.manifest.collections.notice_log = {
      count: 2,
      ids_sha256: hashIds(["n1", "n2"]),
      growth: "append-only",
    }
    const pb = makeGrowthPb({
      collections: world.collections,
      records: world.records,
    })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.ok(
      result.errors.some(
        (e) => /notice_log baseline ids_sha256 mismatch/.test(e) && /row deleted/.test(e)
      )
    )
  })

  it("runProbe orders the prefix on id when created ties (edge)", async () => {
    const world = matchingWorld()
    world.records.notice_log = [
      { id: "n2", created: "1970-01-01 00:00:00.000Z" },
      { id: "n1", created: "1970-01-01 00:00:00.000Z" },
    ]
    world.manifest.collections.notice_log = {
      count: 1,
      ids_sha256: hashIds(["n1"]),
      growth: "append-only",
    }
    const pb = makeGrowthPb({
      collections: world.collections,
      records: world.records,
    })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
  })

  it("runProbe reports an unreadable append-only baseline read rather than passing (error)", async () => {
    const world = matchingWorld()
    world.records.notice_log = [{ id: "n1", created: "2026-08-20 00:00:00.000Z" }]
    world.manifest.collections.notice_log = {
      count: 1,
      ids_sha256: hashIds(["n1"]),
      growth: "append-only",
    }
    const pb = makeGrowthPb({
      collections: world.collections,
      records: world.records,
      throwOnSort: new Error("sort unsupported"),
    })
    const result = await runProbe({ pb, manifest: world.manifest, root })
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /unreadable collection notice_log/.test(e)))
  })

  it("growthClass names exactly the three append-only collections (expected)", () => {
    assert.deepEqual(Object.keys(APPEND_ONLY).sort(), [
      "artworks",
      "captions",
      "notice_log",
    ])
    assert.equal(growthClass("notice_log"), "append-only")
    assert.equal(growthClass("tasks"), "pinned")
    assert.equal(growthClass("hasOwnProperty"), "pinned")
    for (const reason of Object.values(APPEND_ONLY)) {
      assert.match(String(reason), /\.mjs:\d/)
    }
  })
})
