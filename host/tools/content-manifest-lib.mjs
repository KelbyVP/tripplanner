/**
 * Phase A content manifest generator and parser (A.2 / A.5).
 * Per collection: row count and sha256 of ids sorted.
 * Encoding: SHA-256 of UTF-8 sorted ids joined by LF (no trailing newline).
 * Read-only. Fail closed without a live source. Never talks to the
 * health-tracker port.
 * Depth is a parameter, not a constant: a re-baseline mints a new depth
 * (2, 3, ...); DEFAULT_DEPTH is only the fallback when none is given.
 * MANIFEST_HEADING_RE is the one shared definition of "what a manifest
 * heading looks like" - host/tools/verify-prod.mjs imports it from here rather
 * than keeping its own copy, so the shape is asserted in exactly one place.
 */
import { createHash } from "node:crypto"
import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { adminEnv, connectAdmin } from "./artwork-cli-bootstrap.mjs"
import { PINNED, growthClass } from "./lib/append-only.mjs"
import { loadTopology } from "./lib/pb-connect.mjs"

const DATE_RE = /^\d{4}-\d{2}-\d{2}$/
const SHA256_RE = /^[a-f0-9]{64}$/
const EMPTY_SHA256 = createHash("sha256").update("", "utf8").digest("hex")
const topology = loadTopology()

export const IDS_ENCODING = "sha256-utf8-lf-sorted-ids"
export const DEFAULT_HOST = topology.host_name
// Provenance is not defaultable. A default that names one past operator
// signs every future manifest with a name that did not run it, which is
// exactly the defect this constant used to carry ("grok-execute-plan").
// The fallback now claims nobody; --write refuses to land a file that
// would record it, so the honest string only ever reaches a dry run.
export const DEFAULT_OPERATOR = "unattributed"
export const DEFAULT_DEPTH = 2

// A content manifest names its Phase A depth. The depth advances on every
// re-baseline, so match the shape and read the number rather than pinning one.
export const MANIFEST_HEADING_RE = /Phase A depth (\d+)\b/

function requireDepth(depth) {
  const d = depth == null ? DEFAULT_DEPTH : depth
  if (!Number.isInteger(d) || d < 1) throw new Error("invalid depth")
  return d
}

export function hashSortedIds(ids) {
  if (!Array.isArray(ids)) throw new Error("ids must be an array")
  const sorted = ids.map((id) => String(id)).slice().sort()
  return createHash("sha256").update(sorted.join("\n"), "utf8").digest("hex")
}

export function collectionSnapshot(name, ids) {
  if (!name || typeof name !== "string") {
    throw new Error("collection name required")
  }
  if (!Array.isArray(ids)) throw new Error("ids must be an array")
  return {
    name,
    count: ids.length,
    ids_sha256: hashSortedIds(ids),
    growth: growthClass(name),
  }
}

export function isContentCollection(col) {
  if (!col || typeof col !== "object") return false
  const name = String(col.name || "")
  if (!name) return false
  if (name.startsWith("_")) return false
  if (col.type === "view") return false
  return true
}

export function refuseHealthTracker(url) {
  if (!url) throw new Error("TP_URL required")
  const port = topology.health_tracker_port
  if (new RegExp(":" + port + "(?:/|$)").test(String(url))) {
    throw new Error("refusing Health Tracker port :" + port)
  }
}

export function isoDate(value) {
  if (typeof value === "string") {
    if (!DATE_RE.test(value)) throw new Error("invalid date")
    return value
  }
  const d = value instanceof Date ? value : new Date(value)
  if (Number.isNaN(d.getTime())) throw new Error("invalid date")
  return d.toISOString().slice(0, 10)
}

export function datedDocRelPath(date, depth) {
  const day = isoDate(date)
  const d = requireDepth(depth)
  return "docs/phase-a-depth" + d + "-" + day + ".md"
}

export function parseManifestFlags(argv) {
  const flags = {
    write: false,
    date: null,
    host: null,
    operator: null,
    depth: null,
  }
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    const a = args[i]
    if (a === "--write") {
      flags.write = true
      continue
    }
    if (a === "--date" || a === "--host" || a === "--operator" || a === "--depth") {
      const v = args[++i]
      if (v == null || String(v).startsWith("--")) {
        throw new Error(a + " requires a value")
      }
      if (a === "--date") flags.date = String(v)
      else if (a === "--host") flags.host = String(v)
      else if (a === "--operator") flags.operator = String(v)
      // Same validator the builder and the formatter use, so the CLI
      // cannot mint a depth those would refuse.
      else flags.depth = requireDepth(Number(v))
      continue
    }
    throw new Error("unknown flag " + a)
  }
  return flags
}

function recordId(row, collection, index) {
  const id = row && typeof row === "object" ? row.id : row
  if (id == null || id === "") {
    throw new Error("missing id in " + collection + " row " + index)
  }
  return String(id)
}

export function pocketBaseSource(pb) {
  if (!pb) throw new Error("live source required")
  return {
    url: pb.baseUrl || pb.url || "",
    async listCollections() {
      if (!pb.collections || typeof pb.collections.getFullList !== "function") {
        throw new Error("listCollections unavailable")
      }
      return pb.collections.getFullList()
    },
    async listIds(name) {
      if (typeof pb.collection !== "function") {
        throw new Error("collection() unavailable")
      }
      const col = pb.collection(name)
      if (!col || typeof col.getFullList !== "function") {
        throw new Error("getFullList unavailable for " + name)
      }
      const rows = await col.getFullList({ fields: "id" })
      if (!Array.isArray(rows)) {
        throw new Error("ids for " + name + " are not a list")
      }
      return rows.map((row, i) => recordId(row, name, i))
    },
  }
}

export async function liveSourceFromEnv(env, PocketBaseCtor, connect) {
  const cfg = adminEnv(env || {})
  if (!cfg.ok) {
    const err = new Error(cfg.error)
    err.code = "NO_SOURCE"
    throw err
  }
  refuseHealthTracker(cfg.url)
  const login = connect || connectAdmin
  const pb = await login(env, PocketBaseCtor)
  return pocketBaseSource(pb)
}

export async function snapshotFromSource(source) {
  if (!source) throw new Error("live source required")
  if (typeof source.listCollections !== "function") {
    throw new Error("listCollections required")
  }
  if (typeof source.listIds !== "function") {
    throw new Error("listIds required")
  }
  const listed = await source.listCollections()
  if (!Array.isArray(listed)) throw new Error("listCollections must return a list")
  const content = listed.filter(isContentCollection).sort((a, b) => {
    return String(a.name).localeCompare(String(b.name))
  })
  if (content.length < 1) throw new Error("no content collections")
  const snaps = []
  for (const col of content) {
    const raw = await source.listIds(col.name)
    if (!Array.isArray(raw)) {
      throw new Error("ids for " + col.name + " are not a list")
    }
    const ids = raw.map((row, i) => recordId(row, col.name, i))
    snaps.push(collectionSnapshot(col.name, ids))
  }
  return snaps
}

export function buildManifest(meta, collections) {
  const info = meta || {}
  const date = isoDate(info.date)
  const depth = requireDepth(info.depth)
  const rows = Array.isArray(collections) ? collections : []
  const snaps = rows.map((row) => {
    const name = row && row.name
    if (!name) throw new Error("collection name required")
    if (!Array.isArray(row.ids)) throw new Error("ids must be an array")
    if (row.count != null && Number(row.count) !== row.ids.length) {
      throw new Error("count disagrees with ids for " + name)
    }
    return collectionSnapshot(name, row.ids)
  })
  snaps.sort((a, b) => a.name.localeCompare(b.name))
  return {
    date,
    depth,
    host: info.host || DEFAULT_HOST,
    operator: info.operator || DEFAULT_OPERATOR,
    source: info.source || "",
    encoding: IDS_ENCODING,
    collections: snaps,
  }
}

function padCell(value) {
  return String(value == null ? "" : value)
}

export function formatManifestMarkdown(manifest) {
  const m = manifest || {}
  const date = isoDate(m.date)
  const depth = requireDepth(m.depth)
  const host = padCell(m.host || DEFAULT_HOST)
  const operator = padCell(m.operator || DEFAULT_OPERATOR)
  const source = padCell(m.source || "")
  const rows = Array.isArray(m.collections) ? m.collections : []
  const table = rows
    .map((c) => {
      return (
        "| " +
        padCell(c.name) +
        " | " +
        String(c.count) +
        " | `" +
        padCell(c.ids_sha256) +
        "` | " +
        padCell(c.growth || PINNED) +
        " |"
      )
    })
    .join("\n")
  return (
    "# Phase A depth " +
    depth +
    " — content manifest — " +
    date +
    "\n" +
    "\n" +
    "Dated production content snapshot that gates Phase 1 " +
    "(tdd-01-architecture.md §8 A.2 / A.5). Per collection: row count and " +
    "sha256 of ids sorted (UTF-8, LF-joined, no trailing newline).\n" +
    "\n" +
    "| Field | Value |\n" +
    "|---|---|\n" +
    "| Date | " +
    date +
    " |\n" +
    "| Host | " +
    host +
    " |\n" +
    "| Operator | " +
    operator +
    " |\n" +
    "| Source | " +
    source +
    " |\n" +
    "| Encoding | SHA-256 of UTF-8 sorted ids joined by LF (`" +
    IDS_ENCODING +
    "`) |\n" +
    "| Empty collection hash | `" +
    EMPTY_SHA256 +
    "` |\n" +
    "| Health Tracker `:" + topology.health_tracker_port + "` | not contacted |\n" +
    "\n" +
    "## Collections\n" +
    "\n" +
    "| Collection | Rows | ids sha256 | Growth |\n" +
    "|---|---|---|---|\n" +
    table +
    "\n" +
    "\n" +
    "Depth " +
    depth +
    " A2 is this manifest. Next is `host/tools/verify-prod.ps1` (A3) " +
    "and restore rehearsal (A4/A5). Do not treat a generator-only run as " +
    "a production snapshot.\n"
  )
}

function fieldValue(text, label) {
  const re = new RegExp(
    "\\|\\s*" + label + "\\s*\\|\\s*([^|]+?)\\s*\\|",
    "i"
  )
  const m = re.exec(text)
  return m ? m[1].trim() : ""
}

function stripTicks(value) {
  return String(value || "").replace(/`/g, "").trim()
}

export function parseManifestMarkdown(text) {
  const src = String(text || "")
  const heading = MANIFEST_HEADING_RE.exec(src)
  if (!heading) {
    throw new Error("not a Phase A content manifest")
  }
  if (!/## Collections/.test(src)) {
    throw new Error("Collections table missing")
  }
  const depth = Number(heading[1])
  const headingDate = src.match(
    /Phase A depth \d+ [—-] content manifest [—-] (\d{4}-\d{2}-\d{2})/
  )
  const date = headingDate ? headingDate[1] : fieldValue(src, "Date")
  isoDate(date)
  const collections = []
  const lines = src.split(/\r?\n/)
  let inTable = false
  let headerSeen = false
  for (const line of lines) {
    if (/^\| Collection \| Rows \| ids sha256 \|/.test(line)) {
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
    const cells = line.split("|").map((c) => c.trim()).filter((c, i, arr) => {
      return i > 0 && i < arr.length - 1
    })
    if (cells.length < 3) continue
    const name = cells[0]
    const count = Number(cells[1])
    const hash = stripTicks(cells[2]).toLowerCase()
    if (!name) continue
    if (!Number.isInteger(count) || count < 0) {
      throw new Error("collection " + name + " rows must be an integer")
    }
    if (!SHA256_RE.test(hash)) {
      throw new Error("collection " + name + " ids sha256 is not a sha256 hex")
    }
    // A legacy three-column manifest has no Growth cell. Absent means pinned,
    // the strict reading, so docs/phase-a-depth2-2026-08-21.md keeps parsing.
    const growth = stripTicks(cells[3] || PINNED).toLowerCase()
    collections.push({ name, count, ids_sha256: hash, growth })
  }
  if (!headerSeen || collections.length < 1) {
    throw new Error("Collections table missing")
  }
  return {
    date,
    depth,
    host: fieldValue(src, "Host"),
    operator: fieldValue(src, "Operator"),
    source: fieldValue(src, "Source"),
    encoding: IDS_ENCODING,
    collections,
  }
}

async function resolveSource(opts, env) {
  if (opts.source) return opts.source
  if (typeof opts.connect === "function" || opts.PocketBaseCtor) {
    return liveSourceFromEnv(env, opts.PocketBaseCtor, opts.connect)
  }
  return liveSourceFromEnv(env)
}

function sourceLabel(source, url) {
  const live = (source && source.url) || url
  return "live `" + live + "` (read-only)"
}

export async function runManifest(opts) {
  const options = opts || {}
  const env = options.env || process.env
  const argv = options.argv || process.argv.slice(2)
  const flags = parseManifestFlags(argv)
  refuseHealthTracker(env.TP_URL)
  if (flags.date) isoDate(flags.date)
  const operator = flags.operator || options.operator || ""
  // A dry run may print "unattributed"; a written manifest is the durable
  // record of who took the snapshot, so it must name one.
  if (flags.write && !operator) {
    throw new Error("--write requires --operator: a manifest names who ran it")
  }
  const source = await resolveSource(options, env)
  const snaps = await snapshotFromSource(source)
  const date = flags.date || isoDate(options.now || new Date())
  // The flag wins over an injected option: an explicit re-baseline depth
  // beats a caller's default, and requireDepth has already vetted it.
  const requested = flags.depth != null ? flags.depth : options.depth
  const depth = requireDepth(requested)
  const manifest = {
    date,
    depth,
    host: flags.host || options.host || DEFAULT_HOST,
    operator: operator || DEFAULT_OPERATOR,
    source: sourceLabel(source, env.TP_URL),
    encoding: IDS_ENCODING,
    collections: snaps,
  }
  const markdown = formatManifestMarkdown(manifest)
  const rel = datedDocRelPath(date, depth)
  const cwd = options.cwd || process.cwd()
  const path = join(cwd, rel)
  let wrote = false
  if (flags.write) {
    const writer = options.writeFile || writeFileSync
    if (options.mkdir) mkdirSync(dirname(path), { recursive: true })
    writer(path, markdown, "utf8")
    wrote = true
  }
  return { ok: true, wrote, path, rel, markdown, manifest }
}
