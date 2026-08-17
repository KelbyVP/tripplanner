/**
 * Shared bundle version, publish-set pick, and I6 export filter.
 * Domain tools keep convert and stamp.
 */
import { createRequire } from "node:module"
import path from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const defaultCatalog = require(
  path.join(path.dirname(fileURLToPath(import.meta.url)), "../../pb/pb_hooks/catalog.js")
)

export function exportClassOf(collection, catalog) {
  const table = (catalog && catalog.EXPORT_OF) || defaultCatalog.EXPORT_OF || {}
  const key = collection == null ? "" : String(collection)
  const cls = table[key]
  if (cls === "shareable" || cls === "scoped-only" || cls === "never") return cls
  return "never"
}

export function parseScopeFlag(argv) {
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    const a = args[i]
    if (a === "--scope") {
      const v = args[i + 1]
      if (v == null || String(v).startsWith("--")) return ""
      return String(v).trim()
    }
    if (String(a).startsWith("--scope=")) {
      return String(a).slice("--scope=".length).trim()
    }
  }
  return ""
}

export function requireScope(scope) {
  const s = scope == null ? "" : String(scope).trim()
  if (!s) {
    const err = new Error("--scope is required")
    err.code = "TP_SCOPE"
    throw err
  }
  return s
}

export function scopedDestDir(baseDir, scope) {
  return path.join(baseDir, requireScope(scope))
}

export function scopedManifestPath(baseDir, scope, fileName) {
  return path.join(scopedDestDir(baseDir, scope), fileName)
}

export function filterExportRows(rows, opts) {
  const options = opts || {}
  const scope = requireScope(options.scope)
  const cls = exportClassOf(options.collection, options.catalog)
  if (cls === "never") return []
  const out = []
  for (const row of rows || []) {
    if (!row) continue
    const rowScope = row.scope == null ? "" : String(row.scope).trim()
    if (cls === "shareable") {
      if (!rowScope || rowScope === scope) out.push(row)
      continue
    }
    if (rowScope === scope) out.push(row)
  }
  return out
}

export function nextBundleVersion(existing, todayUtc) {
  const date = todayUtc || new Date().toISOString().slice(0, 10)
  const prefix = date.replace(/-/g, ".")
  const current = existing && existing.bundle_version
  if (current && String(current).startsWith(prefix + ".")) {
    const n = parseInt(String(current).slice(prefix.length + 1), 10)
    return prefix + "." + (Number.isFinite(n) ? n + 1 : 1)
  }
  return prefix + ".1"
}

export function pickPublishSet(rows, opts) {
  const defaultRole = opts && opts.defaultRole != null ? opts.defaultRole : ""
  const list = (rows || [])
    .slice()
    .sort((a, b) =>
      String(b.updated || b.created || "").localeCompare(
        String(a.updated || a.created || "")
      )
    )
  const seen = {}
  const publish = []
  const supersede = []
  for (const row of list) {
    const k = String(row.subject_key) + "|" + String(row.role || defaultRole)
    if (!seen[k]) {
      seen[k] = row
      publish.push(row)
    } else {
      supersede.push(row)
    }
  }
  return { publish, supersede }
}
