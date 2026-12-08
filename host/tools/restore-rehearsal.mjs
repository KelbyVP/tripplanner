/**
 * A.5 restore rehearsal against a third-port copy.
 * Counts and id hashes vs the content manifest. Never migrate down.
 */
import { spawnSync } from "node:child_process"
import { existsSync, readFileSync, realpathSync, statSync, writeFileSync } from "node:fs"
import { dirname, join, resolve, win32 as win32Path } from "node:path"
import { fileURLToPath } from "node:url"
import {
  compareCounts,
  defaultConnect,
  parseManifest,
  snapshotLive,
} from "./verify-prod.mjs"

import { repoRoot } from "./lib/repo-root.mjs"
import {
  healthTrackerUrl,
  isHealthTrackerUrl,
  loadTopology,
  productionPbData,
  productionUrl,
} from "./lib/pb-connect.mjs"

const here = dirname(fileURLToPath(import.meta.url))
const defaultRoot = repoRoot()
const topology = loadTopology()

export const FORBIDDEN_PORTS = {
  healthTracker: topology.health_tracker_port,
  production: topology.tripplanner_port,
}
export const PRODUCTION_PB_DATA = productionPbData(topology)
export const DEFAULT_PROD_URL = productionUrl(topology)
export const DEFAULT_HEALTH_TRACKER_URL = healthTrackerUrl(topology)

function refusingHealthTracker() {
  return "refusing Health Tracker port " + FORBIDDEN_PORTS.healthTracker
}

function refusingProductionPort() {
  return "refusing production port " + FORBIDDEN_PORTS.production + " as rehearsal port"
}

const ROLLBACK = "pb_data restore, never migrate down"

function normalizeWinPath(p) {
  return String(p || "")
    .replace(/\//g, "\\")
    .replace(/\\+$/, "")
    .toLowerCase()
}

export function parsePort(value) {
  if (value == null || value === "") return null
  if (typeof value === "number") {
    if (!Number.isInteger(value)) return null
    return value
  }
  const s = String(value).trim()
  if (!/^\d+$/.test(s)) return null
  return Number(s)
}

export function portFromUrl(url) {
  const m = /:(\d+)(?:\/|$)/.exec(String(url || ""))
  if (!m) return null
  return Number(m[1])
}

export function isProductionPbData(p, io) {
  if (!p) return false
  const target = normalizeWinPath(PRODUCTION_PB_DATA)
  if (normalizeWinPath(p) === target) return true
  const cwd = (io && io.cwd) || process.cwd()
  const resolver = /^[A-Za-z]:[\\/]/.test(String(cwd)) || /^[A-Za-z]:[\\/]/.test(PRODUCTION_PB_DATA) ? win32Path.resolve : resolve
  if (normalizeWinPath(resolver(String(cwd), String(p))) === target) return true
  const realFn = io && typeof io.realpathSync === "function" ? io.realpathSync : null
  if (!realFn) return false
  try {
    const real = realFn(String(p))
    return Boolean(real) && normalizeWinPath(real) === target
  } catch {
    return false
  }
}

export function assertRehearsalPort(port) {
  const n = typeof port === "number" && Number.isInteger(port) ? port : parsePort(port)
  if (n == null || n < 1 || n > 65535) {
    throw new Error("rehearsal port required")
  }
  if (n === FORBIDDEN_PORTS.healthTracker) {
    throw new Error(refusingHealthTracker())
  }
  if (n === FORBIDDEN_PORTS.production) {
    throw new Error(refusingProductionPort())
  }
  return n
}

export function assertCopyPath(path, io) {
  const fs = Object.assign({ existsSync, statSync, realpathSync }, io || {})
  if (path == null || String(path).trim() === "") {
    throw new Error("copy path required")
  }
  const copyPath = String(path)
  if (isProductionPbData(copyPath, fs)) {
    throw new Error("refusing to serve production pb_data")
  }
  if (!fs.existsSync(copyPath)) {
    throw new Error("missing copy path: " + copyPath)
  }
  let st
  try {
    st = fs.statSync(copyPath)
  } catch {
    throw new Error("missing copy path: " + copyPath)
  }
  if (!st || typeof st.isDirectory !== "function" || !st.isDirectory()) {
    throw new Error("copy path is not a directory")
  }
  if (!fs.existsSync(join(copyPath, "data.db"))) {
    throw new Error("copy path missing data.db")
  }
  if (typeof fs.realpathSync === "function") {
    try {
      const real = fs.realpathSync(copyPath)
      if (real && isProductionPbData(real, fs)) {
        throw new Error("refusing to serve production pb_data")
      }
    } catch (e) {
      if (e && /production pb_data/.test(e.message || "")) throw e
    }
  }
  return copyPath
}

export function parseArgs(argv) {
  const out = {
    copyPath: "",
    port: "",
    url: "",
    manifestPath: "",
    prodUrl: "",
    healthTrackerUrl: "",
    email: "",
    password: "",
    outPath: "",
    foundationScript: "",
    preflight: false,
  }
  const args = Array.isArray(argv) ? argv.slice(2) : []
  for (let i = 0; i < args.length; i++) {
    const a = args[i]
    const next = args[i + 1]
    if (a === "--preflight") {
      out.preflight = true
      continue
    }
    if (a === "--copy" && next) {
      out.copyPath = next
      i++
      continue
    }
    if (a === "--port" && next) {
      out.port = next
      i++
      continue
    }
    if (a === "--url" && next) {
      out.url = next
      i++
      continue
    }
    if (a === "--manifest" && next) {
      out.manifestPath = next
      i++
      continue
    }
    if (a === "--prod-url" && next) {
      out.prodUrl = next
      i++
      continue
    }
    if (a === "--health-tracker-url" && next) {
      out.healthTrackerUrl = next
      i++
      continue
    }
    if (a === "--email" && next) {
      out.email = next
      i++
      continue
    }
    if (a === "--password" && next) {
      out.password = next
      i++
      continue
    }
    if (a === "--out" && next) {
      out.outPath = next
      i++
      continue
    }
    if (a === "--foundation-script" && next) {
      out.foundationScript = next
      i++
      continue
    }
  }
  return out
}

function normalizeArgs(args, argv) {
  if (args && typeof args === "object" && !Array.isArray(args)) {
    return {
      copyPath: args.copyPath || "",
      port: args.port != null ? args.port : "",
      url: args.url || "",
      manifestPath: args.manifestPath || "",
      prodUrl: args.prodUrl || "",
      healthTrackerUrl: args.healthTrackerUrl || "",
      email: args.email || "",
      password: args.password || "",
      outPath: args.outPath || "",
      foundationScript: args.foundationScript || "",
      allowInjectedManifest: Boolean(args.allowInjectedManifest),
    }
  }
  if (Array.isArray(args)) return parseArgs(args)
  if (Array.isArray(argv)) return parseArgs(argv)
  return parseArgs([])
}

export function rehearsalEnv(env, flags) {
  const bag = env || {}
  const f = flags || {}
  try {
    const urlRaw = String(f.url || bag.TP_URL || "").trim()
    const portRaw = f.port != null && f.port !== "" ? f.port : bag.TP_REHEARSAL_PORT
    let port = parsePort(portRaw)
    if (port == null && urlRaw) port = portFromUrl(urlRaw)
    if (port == null) return { ok: false, error: "rehearsal port required" }
    assertRehearsalPort(port)

    const url = urlRaw || "http://127.0.0.1:" + port
    const urlPort = portFromUrl(url)
    if (urlPort === FORBIDDEN_PORTS.healthTracker) {
      return { ok: false, error: refusingHealthTracker() }
    }
    if (urlPort === FORBIDDEN_PORTS.production) {
      return { ok: false, error: refusingProductionPort() }
    }
    if (urlPort != null && urlPort !== port) {
      return { ok: false, error: "rehearsal url port does not match --port" }
    }

    const copyPath = String(f.copyPath || bag.TP_REHEARSAL_COPY || "").trim()
    if (!copyPath) return { ok: false, error: "copy path required" }
    assertCopyPath(copyPath)

    const email = String(f.email || bag.TP_ADMIN_EMAIL || "").trim()
    const password = String(f.password || bag.TP_ADMIN_PASSWORD || "").trim()
    if (!email || !password) {
      return { ok: false, error: "TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD required" }
    }

    const manifestPath = String(f.manifestPath || bag.TP_CONTENT_MANIFEST || "").trim()
    if (!manifestPath && !f.allowInjectedManifest) {
      return { ok: false, error: "TP_CONTENT_MANIFEST / --manifest required" }
    }

    const prodUrl = String(f.prodUrl || bag.TP_PROD_URL || DEFAULT_PROD_URL).trim()
    if (isHealthTrackerUrl(prodUrl, topology)) {
      return { ok: false, error: refusingHealthTracker() }
    }
    if (portFromUrl(prodUrl) === port) {
      return { ok: false, error: "production probe must not target the rehearsal port" }
    }

    const healthTrackerUrl = String(
      f.healthTrackerUrl || bag.TP_HEALTH_TRACKER_URL || DEFAULT_HEALTH_TRACKER_URL
    ).trim()
    if (portFromUrl(healthTrackerUrl) !== FORBIDDEN_PORTS.healthTracker) {
      return {
        ok: false,
        error: "Health Tracker probe must target port " + FORBIDDEN_PORTS.healthTracker,
      }
    }

    const outPath = String(f.outPath || bag.TP_A5_OUT || "").trim()
    const foundationScript = String(
      f.foundationScript || bag.TP_FOUNDATION_SCRIPT || join(defaultRoot, "host/tools/check-foundation.ps1")
    ).trim()

    return {
      ok: true,
      copyPath,
      port,
      url,
      email,
      password,
      manifestPath,
      prodUrl,
      healthTrackerUrl,
      outPath,
      foundationScript,
    }
  } catch (e) {
    return { ok: false, error: e && e.message ? e.message : String(e) }
  }
}

export function parseFoundationOutput(output, exitCode) {
  const src = String(output || "")
  const exit = exitCode == null ? 1 : Number(exitCode)
  const col = /(?:^|\r?\n)collections\s+(\d+)/.exec(src)
  const count = col ? Number(col[1]) : 0
  const hasHealthTracker = /(?:^|\r?\n)health_tracker\s+/.test(src)
  const hasTripPlanner = /(?:^|\r?\n)tripplanner\s+/.test(src)
  const errors = []
  if (exit !== 0) errors.push("check-foundation.ps1 not healthy on :" + FORBIDDEN_PORTS.production)
  if (exit === 0 && count < 25) {
    errors.push("check-foundation.ps1 collections " + count + " < 25")
  }
  if (exit === 0 && !hasTripPlanner) {
    errors.push("check-foundation.ps1 missing tripplanner health")
  }
  return {
    ok: errors.length === 0,
    exitCode: exit,
    collections: count,
    hasHealthTracker,
    hasTripPlanner,
    errors,
  }
}

export function healthUrl(url) {
  const u = String(url || "").replace(/\/$/, "")
  if (/\/api\/health$/i.test(u)) return u
  return u + "/api/health"
}

export function healthTrackerAnswers(probe) {
  if (!probe || probe.status !== 200) {
    return { ok: false, error: "Health Tracker :" + FORBIDDEN_PORTS.healthTracker + " did not answer" }
  }
  return { ok: true, status: 200 }
}

export async function fetchHealth(url, fetchFn) {
  const fn = fetchFn === undefined ? globalThis.fetch : fetchFn
  if (typeof fn !== "function") {
    return { status: 0, body: null, error: "fetch unavailable" }
  }
  try {
    const r = await fn(healthUrl(url))
    let body = null
    if (r && typeof r.json === "function") {
      try {
        body = await r.json()
      } catch {
        body = null
      }
    }
    return { status: r && r.status ? r.status : 0, body }
  } catch (e) {
    return {
      status: 0,
      body: null,
      error: e && e.message ? e.message : String(e),
    }
  }
}

export function runFoundationScript(scriptPath, spawnFn) {
  if (!scriptPath) {
    return {
      ok: false,
      exitCode: 1,
      output: "",
      errors: ["check-foundation.ps1 missing"],
    }
  }
  const spawn = spawnFn || spawnSync
  let r
  try {
    r = spawn(
      "powershell.exe",
      ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", scriptPath],
      { encoding: "utf8", timeout: 60000 }
    )
  } catch {
    return {
      ok: false,
      exitCode: 1,
      output: "",
      errors: ["check-foundation.ps1 not healthy on :" + FORBIDDEN_PORTS.production],
    }
  }
  const output = String((r && r.stdout) || "") + String((r && r.stderr) || "")
  const parsed = parseFoundationOutput(output, r && r.status)
  return { ...parsed, output }
}

export function evaluateA5(input) {
  const liveByName = (input && input.liveByName) || {}
  const manifest = (input && input.manifest) || { collections: {} }
  const foundation = input && input.foundation
  const healthTracker = input && input.healthTracker
  const errors = []
  errors.push(...compareCounts(liveByName, manifest))
  if (!foundation || foundation.ok !== true) {
    const extra = foundation && Array.isArray(foundation.errors) ? foundation.errors : []
    if (extra.length) errors.push(...extra)
    else errors.push("check-foundation.ps1 not healthy on :" + FORBIDDEN_PORTS.production)
  }
  if (!healthTracker || healthTracker.ok !== true) {
    errors.push(
      (healthTracker && healthTracker.error) ||
        "Health Tracker :" + FORBIDDEN_PORTS.healthTracker + " did not answer"
    )
  }
  const n = Object.keys(manifest.collections || {}).length
  const ok = errors.length === 0
  return {
    ok,
    errors,
    line: ok
      ? "PASS  a5 counts " +
        n +
        "/" +
        n +
        "  foundation :" +
        FORBIDDEN_PORTS.production +
        "  health-tracker :" +
        FORBIDDEN_PORTS.healthTracker
      : "FAIL  " + errors[0],
    rollback: ROLLBACK,
  }
}

function failClosed(message) {
  const errors = Array.isArray(message) ? message : [String(message)]
  return {
    ok: false,
    exitCode: 1,
    errors,
    line: "FAIL  " + errors[0],
    rollback: ROLLBACK,
  }
}

function parseManifestFile(path, readFile) {
  if (!path) throw new Error("path required")
  const text = readFile(path, "utf8")
  return parseManifest(text)
}

export async function runRehearsal(opts = {}) {
  const env = opts.env || process.env
  const flags = normalizeArgs(opts.args, opts.argv)
  if (opts.copyPath) flags.copyPath = opts.copyPath
  if (opts.port != null && opts.port !== "") flags.port = opts.port
  if (opts.url) flags.url = opts.url
  if (opts.outPath) flags.outPath = opts.outPath
  if (opts.manifestPath) flags.manifestPath = opts.manifestPath
  if (opts.manifest) flags.allowInjectedManifest = true

  const cfg = rehearsalEnv(env, flags)
  if (!cfg.ok) return failClosed(cfg.error)

  let manifest
  try {
    if (opts.manifest) {
      manifest = parseManifest(opts.manifest)
    } else {
      manifest = parseManifestFile(cfg.manifestPath, opts.readFile || readFileSync)
    }
  } catch (e) {
    return failClosed(
      "unreadable manifest: " + (e && e.message ? e.message : String(e))
    )
  }

  let liveByName = opts.liveByName
  if (!liveByName) {
    let pb = opts.pb
    if (!pb) {
      try {
        const connect =
          opts.connect || ((c) => defaultConnect(c, opts.adminConnect))
        pb = await connect({
          url: cfg.url,
          email: cfg.email,
          password: cfg.password,
          adminConnect: opts.adminConnect,
        })
      } catch (e) {
        return failClosed(
          "unreachable rehearsal host: " + (e && e.message ? e.message : String(e))
        )
      }
    }
    try {
      const snap = await snapshotLive(pb, defaultRoot)
      liveByName = snap.manifest.collections
    } catch (e) {
      return failClosed(
        "unreadable rehearsal: " + (e && e.message ? e.message : String(e))
      )
    }
  }

  let foundation = opts.foundation
  if (!foundation) {
    try {
      const run =
        opts.runFoundation ||
        (() => runFoundationScript(cfg.foundationScript, opts.spawn))
      foundation = await run()
    } catch (e) {
      foundation = {
        ok: false,
        errors: [
          "check-foundation.ps1 not healthy on :" + FORBIDDEN_PORTS.production + ": " +
            (e && e.message ? e.message : String(e)),
        ],
      }
    }
  }

  let healthTracker = opts.healthTracker
  if (!healthTracker) {
    const probe = await fetchHealth(cfg.healthTrackerUrl, opts.fetchHealthFn)
    healthTracker = healthTrackerAnswers(probe)
  }

  const evaluated = evaluateA5({
    liveByName,
    manifest,
    foundation,
    healthTracker,
  })
  const payload = {
    ok: evaluated.ok,
    port: cfg.port,
    copyPath: cfg.copyPath,
    url: cfg.url,
    manifestPath: cfg.manifestPath,
    collections: liveByName,
    foundation: {
      ok: Boolean(foundation && foundation.ok),
      exitCode: foundation && foundation.exitCode,
      collections: foundation && foundation.collections,
    },
    healthTracker: { ok: Boolean(healthTracker && healthTracker.ok) },
    errors: evaluated.errors,
    line: evaluated.line,
    rollback: evaluated.rollback,
  }

  if (cfg.outPath) {
    try {
      const write = opts.writeFile || writeFileSync
      write(cfg.outPath, JSON.stringify(payload, null, 2), "utf8")
    } catch (e) {
      return failClosed(
        "unwritable A.5 output: " + (e && e.message ? e.message : String(e))
      )
    }
  }

  if (!evaluated.ok) {
    return {
      ...failClosed(evaluated.errors),
      line: evaluated.line,
      collections: liveByName,
      foundation: payload.foundation,
      healthTracker: payload.healthTracker,
    }
  }
  return {
    ok: true,
    exitCode: 0,
    errors: [],
    line: evaluated.line,
    rollback: evaluated.rollback,
    collections: liveByName,
    foundation: payload.foundation,
    healthTracker: payload.healthTracker,
  }
}

export function preflight(opts) {
  const o = opts || {}
  try {
    assertRehearsalPort(o.port)
    assertCopyPath(o.copyPath, o.io)
    return { ok: true }
  } catch (e) {
    return { ok: false, error: e && e.message ? e.message : String(e) }
  }
}

export async function main(argv = process.argv, opts = {}) {
  const flags = parseArgs(Array.isArray(argv) ? argv : [])
  if (flags.preflight) {
    const result = preflight({
      port: flags.port,
      copyPath: flags.copyPath,
      io: opts && opts.io,
    })
    if (!result.ok) return failClosed(result.error)
    return { ok: true, exitCode: 0, errors: [], line: "PASS  preflight" }
  }
  return runRehearsal({
    ...opts,
    argv,
    env: opts.env || process.env,
  })
}

export function isMainModule(argv = process.argv, metaUrl = import.meta.url) {
  return Boolean(argv[1]) && resolve(argv[1]) === fileURLToPath(metaUrl)
}

export function runCli(argv = process.argv, runFn = main) {
  if (!isMainModule(argv)) return
  return runFn(argv)
    .then((result) => {
      if (result && result.ok) {
        console.log(result.line || "PASS  restore-rehearsal")
        process.exit(0)
        return
      }
      const msg =
        (result && result.errors && result.errors[0]) || "restore-rehearsal failed"
      console.error("FAIL  " + msg)
      process.exit((result && result.exitCode) || 1)
    })
    .catch((err) => {
      console.error(err)
      process.exit(1)
    })
}

if (isMainModule()) {
  runCli()
}
