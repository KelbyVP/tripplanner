/**
 * Phase A restore rehearsal: third-port copy, A.5 counts and id hashes,
 * check-foundation.ps1 on :8091, :8090 still answers. Never migrate down.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { createHash } from "node:crypto"
import {
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  rmSync,
  writeFileSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { hasPb, authAdmin } from "../support/index.js"
import { hashIds, parseManifest, snapshotLive } from "../../tools/verify-prod.mjs"
import { repoRoot } from "../support/repo-root.js"
import {
  FORBIDDEN_PORTS,
  PRODUCTION_PB_DATA,
  DEFAULT_PROD_URL,
  DEFAULT_HEALTH_TRACKER_URL,
  parsePort,
  portFromUrl,
  parseArgs,
  rehearsalEnv,
  isProductionPbData,
  assertRehearsalPort,
  assertCopyPath,
  preflight,
  parseFoundationOutput,
  healthTrackerAnswers,
  healthUrl,
  fetchHealth,
  runFoundationScript,
  evaluateA5,
  runRehearsal,
  isMainModule,
  runCli,
  main,
} from "../../tools/restore-rehearsal.mjs"

const root = repoRoot()
const mjsPath = join(root, "host/tools/restore-rehearsal.mjs")
const ps1Path = join(root, "host/tools/restore-rehearsal.ps1")
const foundationPath = join(root, "host/tools/check-foundation.ps1")
const emptyHash = createHash("sha256").update("", "utf8").digest("hex")

function tempCopy(opts = {}) {
  const dir = mkdtempSync(join(tmpdir(), "tp-rehearsal-copy-"))
  if (opts.asFile) {
    writeFileSync(dir + ".db", "x")
    return { dir, path: dir + ".db", cleanup: () => rmSync(dir + ".db", { force: true }) }
  }
  if (opts.withDb !== false) writeFileSync(join(dir, "data.db"), opts.db || "sqlite")
  return {
    dir,
    path: dir,
    cleanup: () => rmSync(dir, { recursive: true, force: true }),
  }
}

function a5Ok() {
  return {
    liveByName: {
      trips: { count: 1, ids_sha256: hashIds(["trip1"]) },
      days: { count: 0, ids_sha256: emptyHash },
    },
    manifest: {
      collections: {
        trips: { count: 1, ids_sha256: hashIds(["trip1"]) },
        days: { count: 0, ids_sha256: emptyHash },
      },
    },
    foundation: {
      ok: true,
      exitCode: 0,
      collections: 33,
      errors: [],
    },
    healthTracker: { ok: true, status: 200 },
  }
}

describe("restore-rehearsal port and copy guards", () => {
  it("pins Health Tracker 8090 and production 8091 as forbidden rehearsal ports (expected)", () => {
    assert.equal(FORBIDDEN_PORTS.healthTracker, 8090)
    assert.equal(FORBIDDEN_PORTS.production, 8091)
    assert.equal(DEFAULT_PROD_URL, "http://100.102.12.105:8091")
    assert.equal(DEFAULT_HEALTH_TRACKER_URL, "http://127.0.0.1:8090")
    assert.equal(
      PRODUCTION_PB_DATA,
      "Z:\\Dad\\Coding\\TripPlanner\\pb\\pb_data"
    )
  })

  it("assertRehearsalPort refuses 8090 (error)", () => {
    assert.throws(() => assertRehearsalPort(8090), /8090/)
    assert.throws(() => assertRehearsalPort("8090"), /8090/)
    assert.throws(() => assertRehearsalPort(parsePort("8090")), /Health Tracker/)
  })

  it("assertRehearsalPort refuses 8091 as the rehearsal port (error)", () => {
    assert.throws(() => assertRehearsalPort(8091), /8091/)
    assert.throws(() => assertRehearsalPort("8091"), /production/)
  })

  it("assertRehearsalPort accepts a third port and refuses junk (expected/error)", () => {
    assert.equal(assertRehearsalPort(18093), 18093)
    assert.equal(assertRehearsalPort("28091"), 28091)
    assert.throws(() => assertRehearsalPort(0), /port/)
    assert.throws(() => assertRehearsalPort(65536), /port/)
    assert.throws(() => assertRehearsalPort(1.5), /port/)
    assert.throws(() => assertRehearsalPort("nope"), /port/)
    assert.throws(() => assertRehearsalPort(""), /port/)
    assert.throws(() => assertRehearsalPort(null), /port/)
    assert.equal(parsePort(18093), 18093)
    assert.equal(parsePort(" 42 "), 42)
    assert.equal(parsePort(undefined), null)
    assert.equal(parsePort("8.0"), null)
  })

  it("portFromUrl reads the listener and treats a missing port as absent (edge)", () => {
    assert.equal(portFromUrl("http://127.0.0.1:18093"), 18093)
    assert.equal(portFromUrl("http://100.102.12.105:8091/"), 8091)
    assert.equal(portFromUrl("http://127.0.0.1:8090/api/health"), 8090)
    assert.equal(portFromUrl("http://127.0.0.1"), null)
    assert.equal(portFromUrl(""), null)
  })

  it("isProductionPbData pins the SERVER-2019 data dir across slash and case (expected)", () => {
    assert.equal(isProductionPbData(PRODUCTION_PB_DATA), true)
    assert.equal(isProductionPbData("Z:/Dad/Coding/TripPlanner/pb/pb_data/"), true)
    assert.equal(isProductionPbData("z:\\dad\\coding\\tripplanner\\pb\\pb_data"), true)
    assert.equal(
      isProductionPbData("Z:\\Dad\\Coding\\TripPlanner\\backups\\2026-08-21\\pb_data"),
      false
    )
    assert.equal(isProductionPbData(""), false)
  })

  it("isProductionPbData refuses a relative pb_data that resolves to production (error)", () => {
    const prodParent = "Z:\\Dad\\Coding\\TripPlanner\\pb"
    assert.equal(isProductionPbData("pb_data", { cwd: prodParent }), true)
    assert.equal(isProductionPbData(".\\pb_data", { cwd: prodParent }), true)
    assert.equal(isProductionPbData("pb_data", { cwd: "C:\\other" }), false)
    assert.equal(
      isProductionPbData("C:\\scratch\\copy", {
        realpathSync: () => PRODUCTION_PB_DATA,
      }),
      true
    )
  })

  it("assertCopyPath refuses a missing copy path (error)", () => {
    assert.throws(() => assertCopyPath(""), /copy path/)
    assert.throws(() => assertCopyPath(null), /copy path/)
    assert.throws(
      () => assertCopyPath(join(root, "missing-pb-data-copy-dir")),
      /missing copy path/
    )
  })

  it("assertCopyPath refuses production pb_data, a file, and a dir without data.db (error)", () => {
    assert.throws(() => assertCopyPath(PRODUCTION_PB_DATA), /production pb_data/)
    assert.throws(
      () => assertCopyPath("pb_data", { cwd: "Z:\\Dad\\Coding\\TripPlanner\\pb" }),
      /production pb_data/
    )
    const file = tempCopy({ asFile: true })
    const empty = tempCopy({ withDb: false })
    try {
      assert.throws(() => assertCopyPath(file.path), /not a directory|copy path/)
      assert.throws(() => assertCopyPath(empty.path), /data\.db/)
    } finally {
      file.cleanup()
      empty.cleanup()
    }
  })

  it("assertCopyPath accepts a directory that holds data.db (expected)", () => {
    const copy = tempCopy()
    try {
      assert.equal(assertCopyPath(copy.path), copy.path)
    } finally {
      copy.cleanup()
    }
  })

  it("assertCopyPath refuses a copy whose realpath is production pb_data (error)", () => {
    const copy = tempCopy()
    try {
      let n = 0
      assert.throws(
        () =>
          assertCopyPath(copy.path, {
            existsSync() {
              return true
            },
            statSync() {
              return { isDirectory: () => true }
            },
            realpathSync() {
              n += 1
              return n === 1 ? copy.path : PRODUCTION_PB_DATA
            },
          }),
        /production pb_data/
      )
      assert.equal(
        assertCopyPath(copy.path, {
          existsSync() {
            return true
          },
          statSync() {
            return { isDirectory: () => true }
          },
          realpathSync() {
            throw new Error("eacces")
          },
        }),
        copy.path
      )
    } finally {
      copy.cleanup()
    }
  })

  it("assertCopyPath fails closed when stat throws or is not a directory (error)", () => {
    assert.throws(
      () =>
        assertCopyPath("C:\\copy", {
          existsSync() {
            return true
          },
          statSync() {
            throw new Error("eacces")
          },
        }),
      /missing copy path/
    )
    assert.throws(
      () =>
        assertCopyPath("C:\\copy", {
          existsSync() {
            return true
          },
          statSync() {
            return {}
          },
        }),
      /not a directory/
    )
  })
})

describe("restore-rehearsal args and env", () => {
  it("parseArgs reads known flags and ignores a dangling flag (edge)", () => {
    const parsed = parseArgs([
      "node",
      "restore-rehearsal.mjs",
      "--copy",
      "C:\\copy",
      "--port",
      "18093",
      "--url",
      "http://127.0.0.1:18093",
      "--manifest",
      "m.md",
      "--prod-url",
      "http://100.102.12.105:8091",
      "--health-tracker-url",
      "http://127.0.0.1:8090",
      "--email",
      "a@b.c",
      "--password",
      "secret",
      "--out",
      "out.json",
      "--unknown",
      "--copy",
    ])
    assert.equal(parsed.copyPath, "C:\\copy")
    assert.equal(parsed.port, "18093")
    assert.equal(parsed.url, "http://127.0.0.1:18093")
    assert.equal(parsed.manifestPath, "m.md")
    assert.equal(parsed.prodUrl, "http://100.102.12.105:8091")
    assert.equal(parsed.healthTrackerUrl, "http://127.0.0.1:8090")
    assert.equal(parsed.email, "a@b.c")
    assert.equal(parsed.password, "secret")
    assert.equal(parsed.outPath, "out.json")
    const withFoundation = parseArgs([
      "node",
      "restore-rehearsal.mjs",
      "--foundation-script",
      "host/tools/check-foundation.ps1",
    ])
    assert.equal(withFoundation.foundationScript, "host/tools/check-foundation.ps1")
    const empty = parseArgs(undefined)
    assert.equal(empty.copyPath, "")
  })

  it("rehearsalEnv fails closed on missing copy, port, manifest, creds, and 8090 (error)", () => {
    const copy = tempCopy()
    const base = {
      TP_ADMIN_EMAIL: "a@b.c",
      TP_ADMIN_PASSWORD: "p",
      TP_CONTENT_MANIFEST: join(root, "docs/phase-a-depth2-2026-08-21.md"),
      TP_REHEARSAL_COPY: copy.path,
      TP_REHEARSAL_PORT: "18093",
      TP_URL: "http://127.0.0.1:18093",
    }
    try {
      const missingCopy = rehearsalEnv({ ...base, TP_REHEARSAL_COPY: "" }, {})
      assert.equal(missingCopy.ok, false)
      assert.match(missingCopy.error, /copy path/)
      const missingPort = rehearsalEnv({ ...base, TP_REHEARSAL_PORT: "", TP_URL: "" }, {})
      assert.equal(missingPort.ok, false)
      assert.match(missingPort.error, /port/)
      const missingManifest = rehearsalEnv({ ...base, TP_CONTENT_MANIFEST: "" }, {})
      assert.equal(missingManifest.ok, false)
      assert.match(missingManifest.error, /manifest/)
      const missingCreds = rehearsalEnv(
        { ...base, TP_ADMIN_EMAIL: "", TP_ADMIN_PASSWORD: "" },
        {}
      )
      assert.equal(missingCreds.ok, false)
      assert.match(missingCreds.error, /TP_ADMIN/)
      const ht = rehearsalEnv({ ...base, TP_URL: "http://127.0.0.1:8090" }, { port: "18093" })
      assert.equal(ht.ok, false)
      assert.match(ht.error, /8090/)
      const prodAsRehearsal = rehearsalEnv(
        { ...base, TP_URL: "http://100.102.12.105:8091" },
        { port: "18093" }
      )
      assert.equal(prodAsRehearsal.ok, false)
      assert.match(prodAsRehearsal.error, /8091/)
      const ok = rehearsalEnv(base, { port: "18093", copyPath: copy.path })
      assert.equal(ok.ok, true, ok.error)
      assert.equal(ok.port, 18093)
      assert.equal(ok.copyPath, copy.path)
      const mismatch = rehearsalEnv(base, {
        port: "18093",
        url: "http://127.0.0.1:18094",
        copyPath: copy.path,
      })
      assert.equal(mismatch.ok, false)
      assert.match(mismatch.error, /does not match/)
      const derived = rehearsalEnv(
        { ...base, TP_URL: "", TP_REHEARSAL_PORT: "18093" },
        { copyPath: copy.path }
      )
      assert.equal(derived.ok, true, derived.error)
      assert.equal(derived.url, "http://127.0.0.1:18093")
      const prodCopy = rehearsalEnv(base, {
        port: "18093",
        copyPath: PRODUCTION_PB_DATA,
      })
      assert.equal(prodCopy.ok, false)
      assert.match(prodCopy.error, /production pb_data/)
    } finally {
      copy.cleanup()
    }
  })
})

describe("A.5 foundation, health tracker, and count compare", () => {
  it("parseFoundationOutput requires exit 0, collections, and tripplanner (expected/error)", () => {
    const healthy = [
      "collections 33",
      "activities, trips, users",
      'health_tracker {"code":200,"message":"API is healthy."}',
      'tripplanner {"code":200,"message":"API is healthy."}',
    ].join("\n")
    const parsed = parseFoundationOutput(healthy, 0)
    assert.equal(parsed.ok, true)
    assert.equal(parsed.collections, 33)
    assert.equal(parsed.hasHealthTracker, true)
    assert.equal(parsed.hasTripPlanner, true)
    const down = parseFoundationOutput("collections 3\n", 1)
    assert.equal(down.ok, false)
    assert.ok(down.errors.some((e) => /check-foundation\.ps1/.test(e)))
    const low = parseFoundationOutput(
      "collections 3\nhealth_tracker {}\ntripplanner {}\n",
      0
    )
    assert.equal(low.ok, false)
    assert.ok(low.errors.some((e) => /collections/.test(e)))
    const noTp = parseFoundationOutput(
      "collections 33\nhealth_tracker {}\n",
      0
    )
    assert.equal(noTp.ok, false)
    assert.ok(noTp.errors.some((e) => /tripplanner/.test(e)))
    const empty = parseFoundationOutput("", null)
    assert.equal(empty.ok, false)
  })

  it("healthTrackerAnswers requires HTTP 200 on :8090 (expected/error)", () => {
    assert.equal(healthTrackerAnswers({ status: 200 }).ok, true)
    assert.equal(healthTrackerAnswers({ status: 500 }).ok, false)
    assert.equal(healthTrackerAnswers({ status: 0 }).ok, false)
    assert.equal(healthTrackerAnswers(null).ok, false)
    assert.match(healthTrackerAnswers({ status: 0 }).error, /8090/)
    assert.equal(healthUrl("http://127.0.0.1:8090"), "http://127.0.0.1:8090/api/health")
    assert.equal(
      healthUrl("http://127.0.0.1:8090/api/health"),
      "http://127.0.0.1:8090/api/health"
    )
  })

  it("fetchHealth uses the injected fetch and fails closed on throw (error/edge)", async () => {
    const ok = await fetchHealth("http://127.0.0.1:8090", async (url) => {
      assert.equal(url, "http://127.0.0.1:8090/api/health")
      return { status: 200, json: async () => ({ code: 200 }) }
    })
    assert.equal(ok.status, 200)
    assert.equal(ok.body.code, 200)
    const badJson = await fetchHealth("http://127.0.0.1:8090", async () => {
      return {
        status: 200,
        json: async () => {
          throw new Error("not json")
        },
      }
    })
    assert.equal(badJson.status, 200)
    assert.equal(badJson.body, null)
    const boom = await fetchHealth("http://127.0.0.1:8090", async () => {
      throw new Error("ECONNREFUSED")
    })
    assert.equal(boom.status, 0)
    assert.match(boom.error, /ECONNREFUSED/)
    const noFetch = await fetchHealth("http://127.0.0.1:8090", null)
    assert.equal(noFetch.status, 0)
    const orig = globalThis.fetch
    globalThis.fetch = async () => ({ status: 200 })
    try {
      const def = await fetchHealth("http://127.0.0.1:8090/")
      assert.equal(def.status, 200)
      assert.equal(def.body, null)
    } finally {
      globalThis.fetch = orig
    }
  })

  it("runFoundationScript pins check-foundation.ps1 and fails closed (expected/error)", () => {
    const healthy = runFoundationScript(foundationPath, () => ({
      status: 0,
      stdout:
        "collections 33\nhealth_tracker {\"code\":200}\ntripplanner {\"code\":200}\n",
      stderr: "",
    }))
    assert.equal(healthy.ok, true)
    assert.equal(healthy.collections, 33)
    const missing = runFoundationScript("", () => ({ status: 0, stdout: "", stderr: "" }))
    assert.equal(missing.ok, false)
    assert.match(missing.errors[0], /check-foundation\.ps1/)
    const threw = runFoundationScript(foundationPath, () => {
      throw new Error("spawn")
    })
    assert.equal(threw.ok, false)
    assert.ok(threw.errors.some((e) => /check-foundation\.ps1/.test(e)))
    const seen = []
    runFoundationScript(foundationPath, (cmd, args) => {
      seen.push({ cmd, args })
      return { status: 1, stdout: "", stderr: "down" }
    })
    assert.equal(seen[0].cmd, "powershell.exe")
    assert.deepEqual(seen[0].args.slice(0, 4), [
      "-NoProfile",
      "-ExecutionPolicy",
      "Bypass",
      "-File",
    ])
    assert.equal(seen[0].args[4], foundationPath)
  })

  it("fails closed when serve-applied packing_plans and captions are absent from the dated manifest (error)", async () => {
    const manifest = parseManifest(
      readFileSync(join(root, "docs/phase-a-depth2-2026-08-21.md"), "utf8")
    )
    const names = Object.keys(manifest.collections)
    assert.equal(names.length, 31)
    assert.equal(manifest.collections.days.count, 17)
    assert.equal(manifest.collections.trips.count, 1)
    assert.equal(manifest.collections.packing_plans, undefined)
    assert.equal(manifest.collections.captions, undefined)
    const liveByName = {
      ...manifest.collections,
      packing_plans: { count: 0, ids_sha256: emptyHash },
      captions: { count: 0, ids_sha256: emptyHash },
    }
    const foundation = {
      ok: true,
      exitCode: 0,
      collections: 31,
      errors: [],
    }
    const healthTracker = { ok: true, status: 200 }
    const evaluated = evaluateA5({
      liveByName,
      manifest,
      foundation,
      healthTracker,
    })
    assert.equal(evaluated.ok, false)
    assert.ok(evaluated.errors.some((e) => /packing_plans/.test(e) && /manifest/.test(e)))
    assert.ok(evaluated.errors.some((e) => /captions/.test(e) && /manifest/.test(e)))
    const copy = tempCopy()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest,
        liveByName,
        foundation,
        healthTracker,
      })
      assert.equal(result.ok, false)
      assert.ok(result.errors.some((e) => /packing_plans/.test(e)))
      assert.ok(result.errors.some((e) => /captions/.test(e)))
    } finally {
      copy.cleanup()
    }
  })

  it("passes A.5 when live matches the dated 31-collection manifest (expected)", async () => {
    const manifest = parseManifest(
      readFileSync(join(root, "docs/phase-a-depth2-2026-08-21.md"), "utf8")
    )
    assert.equal(Object.keys(manifest.collections).length, 31)
    const copy = tempCopy()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest,
        liveByName: manifest.collections,
        foundation: { ok: true, exitCode: 0, collections: 31, errors: [] },
        healthTracker: { ok: true, status: 200 },
      })
      assert.equal(result.ok, true, result.errors && result.errors.join("; "))
      assert.match(result.line, /counts 31\/31/)
    } finally {
      copy.cleanup()
    }
  })

  it("evaluateA5 fails closed on a count or id-hash mismatch (error)", () => {
    const world = a5Ok()
    const pass = evaluateA5(world)
    assert.equal(pass.ok, true)
    assert.match(pass.line, /PASS/)
    assert.match(pass.line, /counts 2\/2/)
    assert.match(pass.line, /:8091/)
    assert.match(pass.line, /:8090/)
    assert.match(pass.rollback, /never migrate down/)

    const countMismatch = evaluateA5({
      ...world,
      liveByName: {
        ...world.liveByName,
        trips: { count: 2, ids_sha256: hashIds(["trip1"]) },
      },
    })
    assert.equal(countMismatch.ok, false)
    assert.ok(countMismatch.errors.some((e) => /trips/.test(e) && /count/.test(e)))

    const hashMismatch = evaluateA5({
      ...world,
      liveByName: {
        ...world.liveByName,
        trips: { count: 1, ids_sha256: hashIds(["other"]) },
      },
    })
    assert.equal(hashMismatch.ok, false)
    assert.ok(hashMismatch.errors.some((e) => /trips/.test(e) && /ids_sha256/.test(e)))
  })

  it("evaluateA5 fails closed when foundation or :8090 fails (error)", () => {
    const world = a5Ok()
    const foundation = evaluateA5({
      ...world,
      foundation: { ok: false, errors: ["check-foundation.ps1 not healthy on :8091"] },
    })
    assert.equal(foundation.ok, false)
    assert.ok(foundation.errors.some((e) => /check-foundation\.ps1/.test(e)))
    const ht = evaluateA5({
      ...world,
      healthTracker: { ok: false, error: "Health Tracker :8090 did not answer" },
    })
    assert.equal(ht.ok, false)
    assert.ok(ht.errors.some((e) => /8090/.test(e)))
    const missing = evaluateA5({
      liveByName: world.liveByName,
      manifest: world.manifest,
    })
    assert.equal(missing.ok, false)
  })
})

describe("runRehearsal with fakes", () => {
  it("fails closed when the copy path is missing (error)", async () => {
    const result = await runRehearsal({
      env: {
        TP_ADMIN_EMAIL: "a@b.c",
        TP_ADMIN_PASSWORD: "p",
        TP_CONTENT_MANIFEST: join(root, "docs/phase-a-depth2-2026-08-21.md"),
        TP_REHEARSAL_PORT: "18093",
        TP_URL: "http://127.0.0.1:18093",
      },
      args: ["node", "restore-rehearsal.mjs"],
    })
    assert.equal(result.ok, false)
    assert.match(result.errors[0], /copy path/)
  })

  it("fails closed when the rehearsal port is 8090 (error)", async () => {
    const copy = tempCopy()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_CONTENT_MANIFEST: join(root, "docs/phase-a-depth2-2026-08-21.md"),
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "8090",
          TP_URL: "http://127.0.0.1:8090",
        },
      })
      assert.equal(result.ok, false)
      assert.match(result.errors[0], /8090/)
    } finally {
      copy.cleanup()
    }
  })

  it("fails closed when the rehearsal port is 8091 (error)", async () => {
    const copy = tempCopy()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_CONTENT_MANIFEST: join(root, "docs/phase-a-depth2-2026-08-21.md"),
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "8091",
          TP_URL: "http://127.0.0.1:8091",
        },
      })
      assert.equal(result.ok, false)
      assert.match(result.errors[0], /8091/)
    } finally {
      copy.cleanup()
    }
  })

  it("fails closed on an A.5 count mismatch without writing rows (error)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    world.liveByName.trips = { count: 99, ids_sha256: hashIds(["trip1"]) }
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_CONTENT_MANIFEST: "ignored.json",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, false)
      assert.ok(result.errors.some((e) => /trips/.test(e) && /count/.test(e)))
    } finally {
      copy.cleanup()
    }
  })

  it("fails closed on an A.5 id-hash mismatch (error)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    world.liveByName.trips = { count: 1, ids_sha256: hashIds(["nope"]) }
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, false)
      assert.ok(result.errors.some((e) => /ids_sha256/.test(e)))
    } finally {
      copy.cleanup()
    }
  })

  it("passes A.5 when counts, hashes, foundation, and :8090 match (expected)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    const dir = mkdtempSync(join(tmpdir(), "tp-a5-out-"))
    const outPath = join(dir, "a5.json")
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        args: { outPath },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, true, result.errors && result.errors.join("; "))
      assert.equal(result.exitCode, 0)
      assert.match(result.line, /PASS/)
      assert.match(result.rollback, /never migrate down/)
      const written = JSON.parse(readFileSync(outPath, "utf8"))
      assert.equal(written.ok, true)
      assert.equal(written.collections.trips.count, 1)
      assert.equal(written.foundation.ok, true)
      assert.equal(written.healthTracker.ok, true)
    } finally {
      copy.cleanup()
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails closed when prod url is 8090 or the rehearsal port (error)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    try {
      const ht = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
          TP_PROD_URL: "http://127.0.0.1:8090",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(ht.ok, false)
      assert.match(ht.errors[0], /8090/)
      const same = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
          TP_PROD_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(same.ok, false)
      assert.match(same.errors[0], /rehearsal/)
    } finally {
      copy.cleanup()
    }
  })

  it("fails closed when the health-tracker url is not port 8090 (error)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
          TP_HEALTH_TRACKER_URL: "http://127.0.0.1:8091",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, false)
      assert.match(result.errors[0], /8090/)
    } finally {
      copy.cleanup()
    }
  })

  it("fails closed on an unreadable manifest file (error)", async () => {
    const copy = tempCopy()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
          TP_CONTENT_MANIFEST: join(root, "missing-rehearsal-manifest.json"),
        },
      })
      assert.equal(result.ok, false)
      assert.match(result.errors[0], /unreadable manifest/)
    } finally {
      copy.cleanup()
    }
  })

  it("fails closed on unreachable rehearsal host (error)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        connect: async () => {
          throw new Error("ECONNREFUSED")
        },
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, false)
      assert.match(result.errors[0], /unreachable/)
    } finally {
      copy.cleanup()
    }
  })

  it("snapshots via injected pb without writing rows (expected)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    const writes = { create: [], update: [], delete: [] }
    const pb = {
      writes,
      collections: {
        async getFullList() {
          return [
            { name: "trips", type: "base" },
            { name: "days", type: "base" },
            { name: "_superusers", type: "auth" },
          ]
        },
      },
      collection(name) {
        return {
          async getFullList() {
            if (name === "trips") return [{ id: "trip1" }]
            return []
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
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        pb,
        manifest: world.manifest,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, true, result.errors && result.errors.join("; "))
      assert.equal(writes.create.length, 0)
      assert.equal(writes.update.length, 0)
      assert.equal(writes.delete.length, 0)
    } finally {
      copy.cleanup()
    }
  })

  it("runs foundation and health probes when they are not injected (edge)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        runFoundation: async () => ({
          ok: true,
          exitCode: 0,
          collections: 33,
          errors: [],
        }),
        fetchHealthFn: async () => ({ status: 200, body: { code: 200 } }),
      })
      assert.equal(result.ok, true, result.errors && result.errors.join("; "))
      const down = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        runFoundation: async () => ({
          ok: false,
          exitCode: 1,
          errors: ["check-foundation.ps1 not healthy on :8091"],
        }),
        fetchHealthFn: async () => ({ status: 0, error: "down" }),
      })
      assert.equal(down.ok, false)
      assert.ok(down.errors.some((e) => /check-foundation\.ps1/.test(e)))
      assert.ok(down.errors.some((e) => /8090/.test(e)))
      const viaSpawn = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        spawn: () => ({
          status: 0,
          stdout:
            "collections 33\nhealth_tracker {\"code\":200}\ntripplanner {\"code\":200}\n",
          stderr: "",
        }),
        fetchHealthFn: async () => ({ status: 200, body: { code: 200 } }),
      })
      assert.equal(viaSpawn.ok, true, viaSpawn.errors && viaSpawn.errors.join("; "))
      const threw = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        runFoundation: async () => {
          throw new Error("foundation boom")
        },
        fetchHealthFn: async () => ({ status: 200 }),
      })
      assert.equal(threw.ok, false)
      assert.ok(threw.errors.some((e) => /foundation boom/.test(e)))
    } finally {
      copy.cleanup()
    }
  })

  it("fails closed when A.5 output cannot be written (error)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        args: { outPath: join(copy.path, "no-such", "a5.json") },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, false)
      assert.match(result.errors[0], /A\.5 output/)
    } finally {
      copy.cleanup()
    }
  })

  it("defaultConnect is used when no client is injected (edge)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    const writes = { create: [], update: [], delete: [] }
    const pb = {
      writes,
      collections: {
        async getFullList() {
          return [
            { name: "trips", type: "base" },
            { name: "days", type: "base" },
          ]
        },
      },
      collection(name) {
        return {
          async getFullList() {
            if (name === "trips") return [{ id: "trip1" }]
            return []
          },
        }
      },
    }
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
        adminConnect: async () => pb,
      })
      assert.equal(result.ok, true, result.errors && result.errors.join("; "))
    } finally {
      copy.cleanup()
    }
  })

  it("covers remaining rehearsalEnv and IO seams (edge/error)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    try {
      assert.throws(() => assertCopyPath("   "), /copy path required/)
      assert.throws(
        () =>
          assertCopyPath("C:\\copy", {
            existsSync() {
              return true
            },
            statSync() {
              return null
            },
          }),
        /not a directory/
      )
      const fromUrl = rehearsalEnv(
        {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_CONTENT_MANIFEST: join(root, "docs/phase-a-depth2-2026-08-21.md"),
          TP_REHEARSAL_COPY: copy.path,
          TP_URL: "http://127.0.0.1:18093",
        },
        {}
      )
      assert.equal(fromUrl.ok, true, fromUrl.error)
      assert.equal(fromUrl.port, 18093)
      const emailOnly = rehearsalEnv(
        {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "",
          TP_CONTENT_MANIFEST: join(root, "docs/phase-a-depth2-2026-08-21.md"),
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        {}
      )
      assert.equal(emailOnly.ok, false)
      assert.match(emailOnly.error, /TP_ADMIN/)
      const noProbe = await fetchHealth("http://127.0.0.1:8090", async () => undefined)
      assert.equal(noProbe.status, 0)
      const emptySpawn = runFoundationScript(foundationPath, () => null)
      assert.equal(emptySpawn.ok, false)
      const missingScript = runFoundationScript(join(root, "host/tools/no-such-foundation.ps1"))
      assert.equal(missingScript.ok, false)
      const bare = evaluateA5(undefined)
      assert.equal(bare.ok, false)
      const emptyFoundationErrors = evaluateA5({
        ...world,
        foundation: { ok: false, errors: [] },
        healthTracker: { ok: false },
      })
      assert.equal(emptyFoundationErrors.ok, false)
      assert.ok(emptyFoundationErrors.errors.some((e) => /check-foundation\.ps1/.test(e)))
      assert.ok(emptyFoundationErrors.errors.some((e) => /8090/.test(e)))
      const argvForm = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
        },
        args: [
          "node",
          "restore-rehearsal.mjs",
          "--copy",
          copy.path,
          "--port",
          "18093",
          "--url",
          "http://127.0.0.1:18093",
          "--manifest",
          "injected",
        ],
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(argvForm.ok, true, argvForm.errors && argvForm.errors.join("; "))
      const noPath = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        args: { allowInjectedManifest: true },
      })
      assert.equal(noPath.ok, false)
      assert.match(noPath.errors[0], /unreadable manifest/)
      const writes = []
      const wrote = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        args: { outPath: "a5.json" },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
        writeFile: (path, body) => {
          writes.push({ path, body })
        },
      })
      assert.equal(wrote.ok, true, wrote.errors && wrote.errors.join("; "))
      assert.equal(writes[0].path, "a5.json")
      const boomConnect = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        connect: async () => {
          throw "down"
        },
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(boomConnect.ok, false)
      assert.match(boomConnect.errors[0], /unreachable/)
    } finally {
      copy.cleanup()
    }
  })

  it("merges explicit runRehearsal opts and null env fallbacks (edge)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    try {
      const fromNull = rehearsalEnv(undefined, undefined)
      assert.equal(fromNull.ok, false)
      assert.equal(healthUrl(undefined).endsWith("/api/health"), true)
      const result = await runRehearsal({
        copyPath: copy.path,
        port: 18093,
        url: "http://127.0.0.1:18093",
        outPath: join(copy.path, "a5-opts.json"),
        manifestPath: join(root, "docs/phase-a-depth2-2026-08-21.md"),
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
        },
        args: { port: 18093, allowInjectedManifest: true },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, true, result.errors && result.errors.join("; "))
      const blankPort = await runRehearsal({
        copyPath: copy.path,
        port: "",
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(blankPort.ok, true, blankPort.errors && blankPort.errors.join("; "))
      const readBoom = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
          TP_CONTENT_MANIFEST: join(copy.path, "m.json"),
        },
        readFile: () => {
          throw "bad manifest"
        },
      })
      assert.equal(readBoom.ok, false)
      assert.match(readBoom.errors[0], /unreadable manifest/)
      const snapBoom = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        pb: {
          collections: {
            async getFullList() {
              throw "snap"
            },
          },
        },
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(snapBoom.ok, false)
      assert.match(snapBoom.errors[0], /unreadable rehearsal/)
      const writeBoom = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        args: { outPath: "a5.json" },
        manifest: world.manifest,
        liveByName: world.liveByName,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
        writeFile: () => {
          throw "disk"
        },
      })
      assert.equal(writeBoom.ok, false)
      assert.match(writeBoom.errors[0], /A\.5 output/)
      const foundBoom = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        manifest: world.manifest,
        liveByName: world.liveByName,
        runFoundation: async () => {
          throw "foundation"
        },
        fetchHealthFn: async () => ({ status: 200 }),
      })
      assert.equal(foundBoom.ok, false)
      assert.ok(foundBoom.errors.some((e) => /foundation/.test(e)))
    } finally {
      copy.cleanup()
    }
  })

  it("fails closed when a rehearsal row has no id (error)", async () => {
    const copy = tempCopy()
    const world = a5Ok()
    const pb = {
      collections: {
        async getFullList() {
          return [{ name: "trips", type: "base" }]
        },
      },
      collection() {
        return {
          async getFullList() {
            return [{}]
          },
        }
      },
    }
    try {
      const result = await runRehearsal({
        env: {
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: "18093",
          TP_URL: "http://127.0.0.1:18093",
        },
        pb,
        manifest: world.manifest,
        foundation: world.foundation,
        healthTracker: world.healthTracker,
      })
      assert.equal(result.ok, false)
      assert.match(result.errors.join("\n"), /missing id|unreadable/)
    } finally {
      copy.cleanup()
    }
  })
})

describe("restore-rehearsal CLI seams", () => {
  it("isMainModule and runCli stay inert when this file is not the entry (boundary)", () => {
    assert.equal(isMainModule([], import.meta.url), false)
    assert.equal(isMainModule(["node", "C:\\\\not-restore-rehearsal.mjs"], import.meta.url), false)
    assert.equal(isMainModule(["node", mjsPath]), true)
    runCli(["node", "C:\\\\not-restore-rehearsal.mjs"], async () => ({ ok: true, exitCode: 0 }))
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
    assert.match(result.errors[0], /copy path|port/)
  })

  it("the node CLI fails closed as the entry module (error)", () => {
    const env = { ...process.env }
    delete env.TP_REHEARSAL_COPY
    delete env.TP_REHEARSAL_PORT
    delete env.TP_URL
    const r = spawnSync(process.execPath, [mjsPath, "--port", "8090"], {
      encoding: "utf8",
      env,
      timeout: 15000,
    })
    assert.notEqual(r.status, 0)
    assert.match((r.stdout || "") + (r.stderr || ""), /8090|copy path|FAIL/)
  })
})

describe("preflight", () => {
  it("refuses forbidden ports, a missing copy, and production data (error)", async () => {
    const ht = preflight({ port: FORBIDDEN_PORTS.healthTracker, copyPath: "x" })
    assert.equal(ht.ok, false)
    assert.match(ht.error, /Health Tracker/)
    const prod = preflight({ port: FORBIDDEN_PORTS.production, copyPath: "x" })
    assert.match(prod.error, /production port/)
    const missing = preflight({ port: 18093, copyPath: join(root, "missing-pb-data-copy") })
    assert.match(missing.error, /missing copy path/)
    const live = preflight({ port: 18093, copyPath: PRODUCTION_PB_DATA })
    assert.match(live.error, /production pb_data/)
    const cli = await main([
      "node",
      "restore-rehearsal.mjs",
      "--preflight",
      "--port",
      String(FORBIDDEN_PORTS.healthTracker),
      "--copy",
      "x",
    ])
    assert.equal(cli.ok, false)
    assert.match(cli.errors[0], /Health Tracker/)
  })
})

describe("restore-rehearsal.ps1 wrapper", { skip: process.platform !== "win32" }, () => {
  it("the rehearsal script exists and is ASCII (expected)", () => {
    assert.equal(existsSync(ps1Path), true)
    const src = readFileSync(ps1Path, "utf8")
    assert.equal(/[^\x00-\x7F]/.test(src), false)
    assert.match(src, /restore-rehearsal\.mjs/)
    assert.match(src, /check-foundation\.ps1/)
  })

  it("refuses 8090/8091, never migrate down, never stops production (boundary)", () => {
    const src = readFileSync(ps1Path, "utf8")
    assert.match(src, /--preflight/)
    assert.match(src, /Get-TripPlannerTopology/)
    const pre = src.indexOf("--preflight")
    const copy = src.indexOf("Copy-Item")
    const spin = src.search(/=\s*Start-LocalPocketBase/)
    assert.ok(pre >= 0 && pre < copy, "preflight must run before the copy")
    assert.ok(pre < spin, "preflight must run before Start-LocalPocketBase")
    const mjsGuards = readFileSync(mjsPath, "utf8")
    assert.match(mjsGuards, /refusing Health Tracker port/)
    assert.match(mjsGuards, /refusing production port/)
    assert.match(mjsGuards, /missing copy path/)
    assert.doesNotMatch(src, /migrate down/)
    assert.doesNotMatch(src, /migrate\s+down/)
    assert.doesNotMatch(src, /LocalPort\s+8090/)
    assert.doesNotMatch(src, /LocalPort\s+8091/)
    assert.match(src, /Copy-Item/)
    // The serve arguments are no longer literals here: the spin-up moved to
    // host/tools/pb-local.ps1's Start-LocalPocketBase, so what this pins is that the
    // scratch copy and the empty migrations dir are what get handed to it.
    assert.match(src, /-DataDir \$script:Scratch/)
    assert.match(src, /_rehearsal_migrations/)
    assert.match(src, /-MigDir \$emptyMig/)
    assert.doesNotMatch(src, /Join-Path \$PbRoot "pb_migrations"/)
    assert.doesNotMatch(src, /Join-Path \$Root "pb\\pb_migrations"/)
    const mjs = readFileSync(mjsPath, "utf8")
    assert.doesNotMatch(mjs, /collection\([^)]*\)\s*\.\s*(create|update|delete)\(/)
    assert.match(mjs, /never migrate down/)
  })

  it("fails closed when -CopyPath is missing (error)", () => {
    const env = { ...process.env }
    delete env.TP_REHEARSAL_COPY
    const r = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        ps1Path,
        "-Port",
        "18093",
      ],
      { encoding: "utf8", env }
    )
    assert.notEqual(r.status, 0)
    assert.match((r.stdout || "") + (r.stderr || ""), /copy path/)
  })

  it("fails closed when -Port is 8090 (error)", () => {
    const covDir = mkdtempSync(join(tmpdir(), "tp-rehearsal-cov-"))
    try {
      const env = { ...process.env, NODE_V8_COVERAGE: covDir }
      const r = spawnSync(
        "powershell.exe",
        [
          "-NoProfile",
          "-ExecutionPolicy",
          "Bypass",
          "-File",
          ps1Path,
          "-CopyPath",
          join(root, "missing-pb-data-copy"),
          "-Port",
          "8090",
        ],
        { encoding: "utf8", env }
      )
      assert.notEqual(r.status, 0)
      assert.doesNotMatch(r.stderr || "", /NativeCommandError|FullyQualifiedErrorId/)
      assert.match((r.stdout || "") + (r.stderr || ""), /8090/)
      const covFiles = existsSync(covDir)
        ? spawnSync("cmd.exe", ["/c", "dir", "/b", covDir], { encoding: "utf8" })
            .stdout.trim()
            .split(/\r?\n/)
            .filter(Boolean)
        : []
      for (const f of covFiles) {
        assert.ok(readFileSync(join(covDir, f)).length > 0, `empty V8 coverage file: ${f}`)
      }
    } finally {
      rmSync(covDir, { recursive: true, force: true })
    }
  })

  it("fails closed when -Port is 8091 (error)", () => {
    const env = { ...process.env }
    const r = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        ps1Path,
        "-CopyPath",
        join(root, "missing-pb-data-copy"),
        "-Port",
        "8091",
      ],
      { encoding: "utf8", env }
    )
    assert.notEqual(r.status, 0)
    assert.match((r.stdout || "") + (r.stderr || ""), /8091/)
  })

  it("fails closed when the copy path does not exist (error)", () => {
    const env = { ...process.env }
    const r = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        ps1Path,
        "-CopyPath",
        join(root, "missing-pb-data-copy"),
        "-Port",
        "18093",
      ],
      { encoding: "utf8", env }
    )
    assert.notEqual(r.status, 0)
    assert.match((r.stdout || "") + (r.stderr || ""), /missing copy path/)
  })

  it("fails closed when -CopyPath is the production pb_data path (error)", () => {
    const env = { ...process.env }
    const r = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        ps1Path,
        "-CopyPath",
        "Z:\\Dad\\Coding\\TripPlanner\\pb\\pb_data",
        "-Port",
        "18093",
      ],
      { encoding: "utf8", env }
    )
    assert.notEqual(r.status, 0)
    assert.match((r.stdout || "") + (r.stderr || ""), /production pb_data/)
  })
})

describe("restore-rehearsal live temp instance", { skip: !hasPb }, () => {
  it("matches a snapshot it just took on the live url as rehearsal (expected)", async () => {
    const copy = tempCopy()
    try {
      const pb = await authAdmin()
      const snap = await snapshotLive(pb, root)
      const liveUrl = process.env.TP_URL
      const livePort = portFromUrl(liveUrl)
      const result = await runRehearsal({
        pb,
        copyPath: copy.path,
        port: livePort,
        url: liveUrl,
        manifest: snap.manifest,
        foundation: {
          ok: true,
          exitCode: 0,
          collections: 33,
          errors: [],
        },
        healthTracker: { ok: true, status: 200 },
        env: {
          TP_ADMIN_EMAIL: process.env.TP_ADMIN_EMAIL,
          TP_ADMIN_PASSWORD: process.env.TP_ADMIN_PASSWORD,
          TP_REHEARSAL_COPY: copy.path,
          TP_REHEARSAL_PORT: String(livePort),
          TP_URL: liveUrl,
        },
      })
      assert.equal(result.ok, true, result.errors && result.errors.join("; "))
    } finally {
      copy.cleanup()
    }
  })
})
