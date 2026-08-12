/**
 * Verify (and optionally rewrite) cash defaults JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node tools/sync-cash-defaults.mjs
 *   node tools/sync-cash-defaults.mjs --write
 */
import fs from "node:fs"
import path from "node:path"
import crypto from "node:crypto"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")

export function stableStringify(value) {
  if (value === null || typeof value !== "object") {
    return JSON.stringify(value)
  }
  if (Array.isArray(value)) {
    return "[" + value.map((v) => stableStringify(v)).join(",") + "]"
  }
  const keys = Object.keys(value).sort()
  return (
    "{" +
    keys
      .map((k) => JSON.stringify(k) + ":" + stableStringify(value[k]))
      .join(",") +
    "}"
  )
}

export function contentHash(pack) {
  const body = {
    observed_on: pack.observed_on,
    disclaimer: pack.disclaimer,
    default_party_size: pack.default_party_size,
    home_currency: pack.home_currency,
    default_cash_operator: pack.default_cash_operator,
    countries: pack.countries,
  }
  return crypto.createHash("sha256").update(stableStringify(body)).digest("hex")
}

export function comparePacks(jsonPack, jsPack) {
  const issues = []
  if (!jsonPack || !jsPack) {
    issues.push("missing pack")
    return { ok: false, issues }
  }
  if (jsonPack.pack_version !== jsPack.pack_version) {
    issues.push(
      "pack_version diverge: json=" +
        jsonPack.pack_version +
        " js=" +
        jsPack.pack_version
    )
  }
  const hj = contentHash(jsonPack)
  const hs = contentHash(jsPack)
  if (hj !== hs) {
    issues.push("content hash diverge: json=" + hj + " js=" + hs)
  }
  return { ok: issues.length === 0, issues, jsonHash: hj, jsHash: hs }
}

export function defaultPaths() {
  const require = createRequire(import.meta.url)
  const { ACTIVE_CASH_PACK_VERSION } = require(
    path.join(root, "pb", "pb_hooks", "cash_planner_lib.js")
  )
  return {
    jsonPath:
      process.env.CASH_PACK_JSON ||
      path.join(
        root,
        "data",
        "cash_defaults",
        "packs",
        ACTIVE_CASH_PACK_VERSION + ".json"
      ),
    jsPath:
      process.env.CASH_PACK_JS ||
      path.join(root, "pb", "pb_hooks", "cash_defaults_pack.js"),
    packVersion: ACTIVE_CASH_PACK_VERSION,
  }
}

export function loadJsonPack(jsonPath) {
  return JSON.parse(fs.readFileSync(jsonPath, "utf8"))
}

export function loadJsPack(jsPath) {
  const require = createRequire(import.meta.url)
  const resolved = require.resolve(jsPath)
  delete require.cache[resolved]
  return require(jsPath)
}

export function writeJsTwin(jsonPack, jsPath) {
  const ver = jsonPack.pack_version || "unknown"
  const header =
    "/**\n" +
    " * Cash defaults pack twin (Brief 04).\n" +
    " * Keep in sync with data/cash_defaults/packs/" +
    ver +
    ".json via tools/sync-cash-defaults.mjs\n" +
    " */\n" +
    "module.exports = "
  fs.writeFileSync(jsPath, header + JSON.stringify(jsonPack, null, 2) + "\n", "utf8")
}

function main() {
  const write = process.argv.includes("--write")
  const { jsonPath, jsPath } = defaultPaths()
  if (!fs.existsSync(jsonPath)) {
    console.error("FAIL sync-cash-defaults: missing JSON " + jsonPath)
    process.exit(1)
  }
  const jsonPack = loadJsonPack(jsonPath)
  if (write) {
    writeJsTwin(jsonPack, jsPath)
  }
  if (!fs.existsSync(jsPath)) {
    console.error("FAIL sync-cash-defaults: missing JS twin " + jsPath)
    process.exit(1)
  }
  const jsPack = loadJsPack(jsPath)
  const result = comparePacks(jsonPack, jsPack)
  if (!result.ok) {
    console.error("FAIL sync-cash-defaults: JSON vs JS twin diverge")
    for (const issue of result.issues) console.error("  " + issue)
    process.exit(1)
  }
  console.log(
    "OK sync-cash-defaults pack_version=" +
      jsonPack.pack_version +
      " hash=" +
      result.jsonHash.slice(0, 12)
  )
}

const isMain =
  process.argv[1] &&
  path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  main()
}
