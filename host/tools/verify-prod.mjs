/**
 * Read-only production probe. Superuser GET only.
 */
import { createHash } from "node:crypto"
import { readFileSync, readdirSync } from "node:fs"
import { createRequire } from "node:module"
import { dirname, join, resolve } from "node:path"
import { fileURLToPath } from "node:url"
import { connectAdmin } from "./artwork-cli-bootstrap.mjs"
import { MANIFEST_HEADING_RE } from "./content-manifest-lib.mjs"
import {
  APPEND_ONLY_CLASS,
  PINNED,
  growthClass,
  isGrowthClass,
} from "./lib/append-only.mjs"
import { isHealthTrackerUrl, loadTopology } from "./lib/pb-connect.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const here = dirname(fileURLToPath(import.meta.url))
const defaultRoot = repoRoot()

export const UNIQUE_CONCERN_SQL =
  "CREATE UNIQUE INDEX idx_tasks_concern ON tasks (concern_key) WHERE concern_key != ''"

const RULE_KEYS = ["listRule", "viewRule", "createRule", "updateRule", "deleteRule"]

// A content manifest names its Phase A depth. The depth advances on every
// re-baseline, so match the shape and read the number rather than pinning one.
// Imported, not redefined: content-manifest-lib.mjs is the manifest format's
// one home, so the verifier depends on the library instead of keeping a
// second copy of the same regex in step with it by hand.
export { MANIFEST_HEADING_RE }

function quotedRule(m) {
  if (m[2] === "null") return null
  if (m[3] != null) return m[3]
  if (m[4] != null) return m[4]
  throw new Error("unreadable 001 rule value")
}

function fillRules(text, re) {
  const out = {}
  re.lastIndex = 0
  let m
  while ((m = re.exec(text))) {
    out[m[1]] = quotedRule(m)
  }
  for (const key of RULE_KEYS) {
    if (!Object.prototype.hasOwnProperty.call(out, key)) {
      throw new Error("001 users/scopes rules missing " + key)
    }
  }
  return out
}

export function parseSpineRules(text) {
  const src = String(text || "")
  const upEnd = src.indexOf("}, (app)")
  const up = upEnd >= 0 ? src.slice(0, upEnd) : src
  const users = fillRules(
    up,
    /users\.(listRule|viewRule|createRule|updateRule|deleteRule)\s*=\s*(null|'([^']*)'|"([^"]*)")/g
  )
  const colStart = up.indexOf("new Collection(")
  const colEnd = up.indexOf("app.save(scopes)")
  if (colStart < 0 || colEnd < 0 || colEnd <= colStart) {
    throw new Error("001 users/scopes rules missing scopes collection")
  }
  const scopes = fillRules(
    up.slice(colStart, colEnd),
    /(listRule|viewRule|createRule|updateRule|deleteRule)\s*:\s*(null|'([^']*)'|"([^"]*)")/g
  )
  return { users, scopes }
}

export const SPECIAL_RULES = parseSpineRules(
  readFileSync(join(defaultRoot, "host/pb_migrations/001_access_spine.js"), "utf8")
)

export function hashIds(ids) {
  const sorted = (ids || []).map(String).sort()
  return createHash("sha256").update(sorted.join("\n"), "utf8").digest("hex")
}

export function parseArgs(argv) {
  const out = { manifestPath: "", url: "", email: "", password: "" }
  const args = Array.isArray(argv) ? argv.slice(2) : []
  for (let i = 0; i < args.length; i++) {
    const a = args[i]
    const next = args[i + 1]
    if (a === "--manifest" && next) {
      out.manifestPath = next
      i++
      continue
    }
    if (a === "--url" && next) {
      out.url = next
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
  }
  return out
}

function normalizeArgs(args, argv) {
  if (args && typeof args === "object" && !Array.isArray(args)) {
    return {
      manifestPath: args.manifestPath || "",
      url: args.url || "",
      email: args.email || "",
      password: args.password || "",
    }
  }
  if (Array.isArray(args)) return parseArgs(args)
  if (Array.isArray(argv)) return parseArgs(argv)
  return { manifestPath: "", url: "", email: "", password: "" }
}

export function probeEnv(env, args) {
  const bag = env || {}
  const flags = args || {}
  const url = String(flags.url || bag.TP_URL || "").trim()
  const email = String(flags.email || bag.TP_ADMIN_EMAIL || "").trim()
  const password = String(flags.password || bag.TP_ADMIN_PASSWORD || "").trim()
  const manifestPath = String(flags.manifestPath || bag.TP_CONTENT_MANIFEST || "").trim()
  if (!url) return { ok: false, error: "TP_URL / --url required" }
  const healthPort = loadTopology().health_tracker_port
  if (isHealthTrackerUrl(url)) {
    return { ok: false, error: "refusing Health Tracker port " + healthPort }
  }
  if (!email || !password) {
    return { ok: false, error: "TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD required" }
  }
  if (!manifestPath) {
    return { ok: false, error: "TP_CONTENT_MANIFEST / --manifest required" }
  }
  return { ok: true, url, email, password, manifestPath }
}

// The manifest may only make a collection's assertion STRICTER than the code
// says, never looser. Declaring `append-only` for a collection that
// host/tools/lib/append-only.mjs calls pinned is a self-certifying exemption and is
// refused; declaring `pinned` for an append-only one - which is what an absent
// Growth cell on a legacy manifest means - is the strict direction and stands.
function readGrowth(name, growthRaw) {
  const growth = String(growthRaw || PINNED)
    .replace(/`/g, "")
    .trim()
    .toLowerCase()
  if (!isGrowthClass(growth)) {
    throw new Error(
      "manifest collection " + name + " growth must be pinned or append-only"
    )
  }
  if (growth === APPEND_ONLY_CLASS && growthClass(name) !== APPEND_ONLY_CLASS) {
    throw new Error(
      "manifest collection " +
        name +
        " growth append-only disagrees with host/tools/lib/append-only.mjs"
    )
  }
  return growth
}

function collectionRow(name, count, hashRaw, growthRaw) {
  if (!name) throw new Error("manifest collection missing name")
  if (!Number.isInteger(count) || count < 0) {
    throw new Error(
      "manifest collection " + name + " count must be a non-negative integer"
    )
  }
  const hash = String(hashRaw || "")
    .replace(/`/g, "")
    .trim()
    .toLowerCase()
  if (!/^[0-9a-f]{64}$/.test(hash)) {
    throw new Error(
      "manifest collection " + name + " ids_sha256 must be 64 hex chars"
    )
  }
  return { count, ids_sha256: hash, growth: readGrowth(name, growthRaw) }
}

function normalizeManifestCollections(data) {
  if (!data || typeof data !== "object") {
    throw new Error("manifest collections missing")
  }
  const raw = data.collections
  if (raw == null) throw new Error("manifest collections missing")
  let entries
  if (Array.isArray(raw)) {
    if (raw.length < 1) throw new Error("manifest has no collections")
    entries = []
    for (const row of raw) {
      if (!row || !row.name) throw new Error("manifest collection missing name")
      entries.push([String(row.name), row])
    }
  } else if (typeof raw === "object") {
    entries = Object.entries(raw)
    if (entries.length < 1) throw new Error("manifest has no collections")
  } else {
    throw new Error("manifest collections must be an object or array")
  }
  const collections = {}
  for (const [name, row] of entries) {
    if (!row || typeof row !== "object") {
      throw new Error("manifest collection " + name + " invalid")
    }
    collections[name] = collectionRow(name, row.count, row.ids_sha256, row.growth)
  }
  return { collections }
}

export function parseManifestMarkdown(text) {
  const src = String(text || "")
  // Any depth is acceptable; a re-baseline mints a new one (depth 2, 3, ...).
  // The depth number is data, not a validator constant - only the shape is checked.
  if (!MANIFEST_HEADING_RE.test(src)) {
    throw new Error("not a Phase A content manifest")
  }
  const collections = {}
  const lines = src.split(/\r?\n/)
  let inTable = false
  let headerSeen = false
  for (const line of lines) {
    if (/^\|\s*Collection\s*\|\s*Rows\s*\|\s*ids sha256\s*\|/.test(line)) {
      inTable = true
      headerSeen = true
      continue
    }
    if (!inTable) continue
    if (!/^\|/.test(line)) {
      inTable = false
      continue
    }
    if (/^\|\s*-+/.test(line)) continue
    const cells = line.split("|").map((c) => c.trim()).filter((_c, i, arr) => {
      return i > 0 && i < arr.length - 1
    })
    if (cells.length < 3) continue
    const name = cells[0]
    if (!name) continue
    const count = Number(cells[1])
    // cells[3] is undefined on a legacy three-column manifest -> pinned.
    collections[name] = collectionRow(name, count, cells[2], cells[3])
  }
  if (!headerSeen || Object.keys(collections).length < 1) {
    throw new Error("Collections table missing")
  }
  return { collections }
}

export function parseManifest(input) {
  if (input && typeof input === "object" && !Array.isArray(input)) {
    return normalizeManifestCollections(input)
  }
  if (typeof input !== "string") {
    throw new Error("manifest collections missing")
  }
  let data
  try {
    data = JSON.parse(input)
  } catch {
    data = null
  }
  if (data && typeof data === "object" && data.collections != null) {
    return normalizeManifestCollections(data)
  }
  return parseManifestMarkdown(input)
}

function parseManifestFile(path, readFile) {
  if (!path) throw new Error("path required")
  const text = readFile(path, "utf8")
  return parseManifest(text)
}

export function loadExpectedRules(root, io) {
  const fs = io || { readdirSync, readFileSync }
  const { RULES, TEMPLATE_OF } = require(
    join(root, "host/pb_hooks/collection_rules.js")
  )
  const expected = {}
  const dir = join(root, "host/pb_migrations")
  let files
  try {
    files = fs.readdirSync(dir)
  } catch (e) {
    throw new Error("unreadable migrations: " + (e && e.message ? e.message : String(e)))
  }
  // The migrations are still read, for the two spine collections 001 builds by
  // hand. The per-collection templates are NOT read from the `define()` calls:
  // `devices` is created T4 in 002 and moved to T7 in 020, and `conflicts` T1
  // then T6, so a regex over the creates would expect production to be serving
  // the template each collection was born with. TEMPLATE_OF is the one home for
  // what a collection carries now (TDD steps 1.4 and 1.13, gap C8).
  for (const file of files) {
    if (!String(file).endsWith(".js")) continue
    let text
    try {
      text = fs.readFileSync(join(dir, file), "utf8")
    } catch (e) {
      throw new Error(
        "unreadable migrations: " + (e && e.message ? e.message : String(e))
      )
    }
    if (/users\.listRule/.test(text) || /name:\s*"scopes"/.test(text)) {
      const special = parseSpineRules(text)
      expected.users = special.users
      expected.scopes = special.scopes
    }
  }
  for (const name of Object.keys(TEMPLATE_OF)) {
    const template = TEMPLATE_OF[name]
    if (template === "special") continue
    const rules = RULES[template]
    if (!rules) throw new Error("unknown template " + template + " for " + name)
    expected[name] = {
      listRule: rules.listRule,
      viewRule: rules.viewRule,
      createRule: rules.createRule,
      updateRule: rules.updateRule,
      deleteRule: rules.deleteRule,
    }
  }
  if (!expected.users || !expected.scopes) {
    throw new Error("001 users/scopes rules missing")
  }
  return expected
}

export function hasUniqueConcernIndex(indexes) {
  if (!Array.isArray(indexes)) return false
  for (const raw of indexes) {
    const s = String(raw).replace(/\s+/g, " ").trim()
    if (
      /CREATE UNIQUE INDEX idx_tasks_concern ON tasks \(concern_key\) WHERE concern_key\s*!=\s*(?:''|"")/i.test(
        s
      )
    ) {
      return true
    }
  }
  return false
}

function appCollections(cols) {
  return (cols || []).filter(
    (c) => c && c.type !== "view" && !String(c.name || "").startsWith("_")
  )
}

function normRule(v) {
  return v == null ? null : String(v)
}

export function compareRules(liveCols, expected, manifest) {
  const errors = []
  const live = appCollections(liveCols)
  const liveNames = new Set(live.map((c) => c.name))
  const documented =
    manifest && manifest.collections && typeof manifest.collections === "object"
      ? manifest.collections
      : null
  for (const name of Object.keys(expected || {}).sort()) {
    if (!liveNames.has(name)) {
      if (documented && !Object.prototype.hasOwnProperty.call(documented, name)) {
        continue
      }
      errors.push("collection " + name + " missing on server")
    }
  }
  for (const col of live) {
    const exp = expected && expected[col.name]
    if (!exp) {
      errors.push("collection " + col.name + " has no RULES template")
      continue
    }
    for (const key of RULE_KEYS) {
      if (normRule(col[key]) !== normRule(exp[key])) {
        errors.push(col.name + " " + key + " mismatch")
      }
    }
  }
  return errors
}

export function compareCounts(liveByName, manifest) {
  const errors = []
  const expCols = (manifest && manifest.collections) || {}
  const names = new Set([
    ...Object.keys(expCols),
    ...Object.keys(liveByName || {}),
  ])
  for (const name of [...names].sort()) {
    const exp = expCols[name]
    const got = liveByName && liveByName[name]
    if (!exp) {
      errors.push("collection " + name + " live but not in manifest")
      continue
    }
    if (!got) {
      errors.push("collection " + name + " in manifest but not live")
      continue
    }
    if (exp.growth === APPEND_ONLY_CLASS) {
      errors.push(...appendOnlyErrors(name, exp, got))
      continue
    }
    if (got.count !== exp.count) {
      errors.push("collection " + name + " count " + got.count + " != " + exp.count)
    }
    if (String(got.ids_sha256).toLowerCase() !== String(exp.ids_sha256).toLowerCase()) {
      errors.push("collection " + name + " ids_sha256 mismatch")
    }
  }
  return errors
}

// Not a skip. The manifest pair is the BASELINE PREFIX - the `count` oldest
// rows, which are exactly the rows the capture saw - and is still asserted
// exactly. Rows appended after the capture are unconstrained; everything the
// equality check caught about the baseline still fails here, with the same
// message shape.
function appendOnlyErrors(name, exp, got) {
  const errors = []
  const hist = got.historical
  if (!hist) {
    errors.push("collection " + name + " append-only but no baseline-prefix read")
    return errors
  }
  if (got.count < exp.count) {
    errors.push(
      "collection " + name + " shrank below baseline " + got.count + " < " + exp.count
    )
  }
  if (hist.count !== exp.count) {
    errors.push(
      "collection " +
        name +
        " baseline rows " +
        hist.count +
        " != " +
        exp.count +
        " (row deleted)"
    )
  }
  if (String(hist.ids_sha256).toLowerCase() !== String(exp.ids_sha256).toLowerCase()) {
    errors.push(
      "collection " +
        name +
        " baseline ids_sha256 mismatch (a baseline row deleted, or a row" +
        " inserted with an older created than the baseline)"
    )
  }
  return errors
}

export async function defaultConnect(cfg, adminConnect = connectAdmin) {
  return adminConnect({
    TP_URL: cfg.url,
    TP_ADMIN_EMAIL: cfg.email,
    TP_ADMIN_PASSWORD: cfg.password,
  })
}

async function listCollections(pb) {
  if (!pb || !pb.collections || typeof pb.collections.getFullList !== "function") {
    throw new Error("collections list unavailable")
  }
  return pb.collections.getFullList()
}

// The baseline prefix is the OLDEST `count` rows by `(created, id)` - the
// capture's own cardinality - and never "the rows before a wall-clock cutoff".
// A cutoff has to be measured at the instant of capture and cannot be recovered
// afterwards; one that is even slightly late counts rows appended after the
// capture as baseline rows and reports a deletion that never happened, and one
// that is early drops captured rows out of the prefix and reports the same
// phantom deletion from the other side. Cardinality has no such instant to get
// wrong: every captured row is older than every row appended after it, so the
// oldest N rows ARE the captured N unless one of them was deleted.
// `(created, id)` is a total order because ids are unique.
async function listIds(pb, name, sort) {
  const opts = { fields: "id", batch: 200 }
  if (sort) opts.sort = sort
  const rows = await pb.collection(name).getFullList(opts)
  const ids = []
  for (const row of rows || []) {
    if (!row || row.id == null || row.id === "") {
      throw new Error("collection " + name + " row missing id")
    }
    ids.push(String(row.id))
  }
  return ids
}

export async function snapshotLive(pb, root) {
  void root
  const cols = appCollections(await listCollections(pb))
  const collections = {}
  for (const col of cols) {
    const ids = await listIds(pb, col.name)
    collections[col.name] = { count: ids.length, ids_sha256: hashIds(ids) }
  }
  return { cols, manifest: { collections } }
}

function failClosed(message) {
  const errors = Array.isArray(message) ? message : [String(message)]
  return {
    ok: false,
    exitCode: 1,
    errors,
    line: "FAIL  " + errors[0],
  }
}

export async function runProbe(opts = {}) {
  const env = opts.env || process.env
  const args = normalizeArgs(opts.args, opts.argv)
  const rootDir = opts.root || defaultRoot

  let cfg = { ok: true, url: "", email: "", password: "", manifestPath: "" }
  if (!opts.pb || !opts.manifest) {
    cfg = probeEnv(env, args)
    if (!opts.pb && !cfg.ok) return failClosed(cfg.error)
    if (!opts.manifest && !cfg.ok) return failClosed(cfg.error)
  }

  let manifest
  try {
    if (opts.manifest) {
      manifest = parseManifest(opts.manifest)
    } else {
      const path = cfg.manifestPath || args.manifestPath
      manifest = parseManifestFile(path, opts.readFile || readFileSync)
    }
  } catch (e) {
    return failClosed("unreadable manifest: " + (e && e.message ? e.message : String(e)))
  }

  let pb = opts.pb
  if (!pb) {
    try {
      const connect = opts.connect || ((c) => defaultConnect(c, opts.adminConnect))
      pb = await connect({
        url: cfg.url,
        email: cfg.email,
        password: cfg.password,
        adminConnect: opts.adminConnect,
      })
    } catch (e) {
      return failClosed("unreachable host: " + (e && e.message ? e.message : String(e)))
    }
  }

  let liveCols
  try {
    liveCols = await listCollections(pb)
  } catch (e) {
    return failClosed("unreadable collections: " + (e && e.message ? e.message : String(e)))
  }

  const app = appCollections(liveCols)
  if (app.length < 1) {
    return failClosed("collection list is empty")
  }

  let expected
  try {
    expected = loadExpectedRules(rootDir, opts.io)
  } catch (e) {
    return failClosed(e && e.message ? e.message : String(e))
  }

  const errors = []
  errors.push(...compareRules(liveCols, expected, manifest))

  const tasks = app.find((c) => c.name === "tasks")
  if (!tasks) {
    errors.push("collection tasks missing on server")
  } else if (!hasUniqueConcernIndex(tasks.indexes)) {
    errors.push("missing unique index idx_tasks_concern")
  }

  const liveByName = {}
  for (const col of app) {
    try {
      const exp = manifest.collections[col.name]
      const appendOnly = Boolean(exp) && exp.growth === APPEND_ONLY_CLASS
      // One read serves both assertions for an append-only collection: the
      // whole list gives the floor, its oldest-first prefix gives the baseline.
      const ids = await listIds(pb, col.name, appendOnly ? "created,id" : "")
      liveByName[col.name] = { count: ids.length, ids_sha256: hashIds(ids) }
      if (appendOnly) {
        const hist = ids.slice(0, exp.count)
        liveByName[col.name].historical = {
          count: hist.length,
          ids_sha256: hashIds(hist),
        }
      }
    } catch (e) {
      errors.push(
        "unreadable collection " +
          col.name +
          ": " +
          (e && e.message ? e.message : String(e))
      )
    }
  }
  errors.push(...compareCounts(liveByName, manifest))

  if (errors.length) return failClosed(errors)
  const n = Object.keys(manifest.collections).length
  // Report the relaxation count so the exception is never silent.
  const relaxed = Object.values(manifest.collections).filter(
    (c) => c.growth === APPEND_ONLY_CLASS
  ).length
  return {
    ok: true,
    exitCode: 0,
    errors: [],
    line:
      "PASS  rules " +
      app.length +
      "/" +
      app.length +
      "  counts " +
      n +
      "/" +
      n +
      "  growth " +
      relaxed +
      " append-only" +
      "  unique-index idx_tasks_concern",
  }
}

export async function main(argv = process.argv, opts = {}) {
  return runProbe({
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
        console.log(result.line || "PASS  verify-prod")
        process.exit(0)
        return
      }
      const msg = (result && result.errors && result.errors[0]) || "verify-prod failed"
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
