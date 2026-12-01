/**
 * Shared pack-twin helpers. JSON is the source of truth; the JS twin must match.
 * Exit nonzero on pack_version or content-hash drift.
 */
import fs from "node:fs"
import path from "node:path"
import crypto from "node:crypto"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"

/** True when `argv` names `metaUrl`'s file as the process entry point. */
export function isMainModule(argv, metaUrl) {
  const args = argv || process.argv
  return Boolean(args[1]) && path.resolve(args[1]) === fileURLToPath(metaUrl)
}

/**
 * The tail every sync-*.mjs wrapper ended with, held six times over: resolve
 * argv[1], compare it to this module, then run the twin and exit on its code.
 * Six copies of an entry-point guard is six chances for one of them to drift
 * out of step with the others, which is the shape this branch keeps closing.
 */
export function runTwinIfMain(metaUrl, twin, argv) {
  const args = argv || process.argv
  if (!isMainModule(args, metaUrl)) return
  process.exit(twin.run({ write: args.includes("--write") }))
}

/**
 * The version named by the one JSON pack in `packsDir`. The filename and
 * pack_version have to match. A directory with two packs has no single
 * active version.
 */
export function activePackVersion(packsDir) {
  const names = fs.readdirSync(packsDir).filter((n) => n.endsWith(".json"))
  if (names.length !== 1) {
    throw new Error(
      "activePackVersion: " + packsDir + " has " + names.length + " json packs"
    )
  }
  const json = JSON.parse(fs.readFileSync(path.join(packsDir, names[0]), "utf8"))
  const version = String((json && json.pack_version) || "")
  if (!version || names[0] !== version + ".json") {
    throw new Error(
      "activePackVersion: filename " + names[0] + " does not match pack_version " + version
    )
  }
  return version
}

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

export function hashFrom(obj) {
  return crypto.createHash("sha256").update(stableStringify(obj)).digest("hex")
}

export function contentHash(pack, keys) {
  if (!keys) {
    return hashFrom(pack)
  }
  const body = {}
  for (const k of keys) {
    body[k] = pack[k]
  }
  return hashFrom(body)
}

export function comparePacks(jsonPack, jsPack, opts) {
  const options = opts || {}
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
  const hash = options.hashFn
    ? options.hashFn
    : (p) => contentHash(p, options.hashKeys)
  const hj = hash(jsonPack)
  const hs = hash(jsPack)
  if (hj !== hs) {
    issues.push("content hash diverge: json=" + hj + " js=" + hs)
  }
  return { ok: issues.length === 0, issues, jsonHash: hj, jsHash: hs }
}

export function loadJson(jsonPath) {
  return JSON.parse(fs.readFileSync(jsonPath, "utf8"))
}

export function loadJs(jsPath) {
  const require = createRequire(import.meta.url)
  const resolved = require.resolve(jsPath)
  delete require.cache[resolved]
  return require(jsPath)
}

export const loadJsonPack = loadJson
export const loadJsPack = loadJs

function twinHeader(jsonPack, opts) {
  const ver = jsonPack.pack_version || "unknown"
  if (typeof opts === "string") {
    return opts
  }
  const options = opts || {}
  if (typeof options.header === "function") {
    return options.header(ver)
  }
  if (options.header) {
    return options.header
  }
  if (options.brief && options.dataRel && options.tool) {
    return (
      "/**\n" +
      " * " +
      options.brief +
      "\n" +
      " * Keep in sync with " +
      options.dataRel +
      ver +
      ".json via " +
      options.tool +
      "\n" +
      " */\n" +
      "module.exports = "
    )
  }
  return "module.exports = "
}

export function writeJsTwin(jsonPack, jsPath, opts) {
  const header = twinHeader(jsonPack, opts)
  fs.writeFileSync(jsPath, header + JSON.stringify(jsonPack, null, 2) + "\n", "utf8")
}

/**
 * One factory per pack. Wrappers pass config and re-export the functions
 * existing tests already import.
 */
export function makeTwin(config) {
  const cfg = config || {}
  const hashKeys = cfg.hashKeys
  const header = cfg.header
  const banner = cfg.banner || "sync-pack-twin"
  const validatePack = cfg.validatePack

  function contentHashFn(pack) {
    return contentHash(pack, hashKeys)
  }

  function comparePacksFn(jsonPack, jsPack) {
    return comparePacks(jsonPack, jsPack, { hashKeys })
  }

  function defaultPaths() {
    return typeof cfg.paths === "function" ? cfg.paths() : cfg.paths || {}
  }

  function loadJsonPack(jsonPath) {
    return loadJson(jsonPath)
  }

  function loadJsPack(jsPath) {
    return loadJs(jsPath)
  }

  function writeJsTwinFn(jsonPack, jsPath) {
    writeJsTwin(jsonPack, jsPath, header)
  }

  function run(opts) {
    const options = opts || {}
    return runMain({
      paths: options.paths || defaultPaths(),
      hashKeys,
      validatePack,
      banner,
      header,
      write: options.write,
      log: options.log,
      error: options.error,
    })
  }

  return {
    HASH_KEYS: hashKeys,
    TWIN_HEADER: header,
    stableStringify,
    contentHash: contentHashFn,
    comparePacks: comparePacksFn,
    defaultPaths,
    loadJsonPack,
    loadJsPack,
    writeJsTwin: writeJsTwinFn,
    run,
    validatePack,
    LICENSE_ALLOWED: cfg.LICENSE_ALLOWED,
  }
}

export function runMain(config) {
  const cfg = config || {}
  const paths = cfg.paths || {}
  const jsonPath = paths.jsonPath
  const jsPath = paths.jsPath
  const banner = cfg.banner || "sync-pack-twin"
  const log = cfg.log || console.log
  const error = cfg.error || console.error
  const write =
    cfg.write != null ? !!cfg.write : process.argv.includes("--write")
  if (!fs.existsSync(jsonPath)) {
    error("FAIL " + banner + ": missing JSON " + jsonPath)
    return 1
  }
  const jsonPack = loadJson(jsonPath)
  if (cfg.validatePack) {
    const valid = cfg.validatePack(jsonPack)
    if (!valid.ok) {
      error("FAIL " + banner + ": pack invalid")
      for (const issue of valid.issues) error("  " + issue)
      return 1
    }
  }
  if (write) {
    writeJsTwin(jsonPack, jsPath, cfg.header)
  }
  if (!fs.existsSync(jsPath)) {
    error("FAIL " + banner + ": missing JS twin " + jsPath)
    return 1
  }
  const jsPack = loadJs(jsPath)
  const result = comparePacks(jsonPack, jsPack, {
    hashKeys: cfg.hashKeys,
    hashFn: cfg.hashFn,
  })
  if (!result.ok) {
    error("FAIL " + banner + ": JSON vs JS twin diverge")
    for (const issue of result.issues) error("  " + issue)
    return 1
  }
  log(
    "OK " +
      banner +
      " pack_version=" +
      jsonPack.pack_version +
      " hash=" +
      result.jsonHash.slice(0, 12)
  )
  return 0
}
