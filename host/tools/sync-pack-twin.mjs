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

function isPlainObject(value) {
  return !!value && typeof value === "object" && !Array.isArray(value)
}

function fill(template, vars) {
  const text = template == null ? "" : String(template)
  return text.replace(/\{(\w+)\}/g, (_, name) =>
    vars[name] == null ? "" : String(vars[name])
  )
}

function jsonText(value) {
  return String(JSON.stringify(value))
}

function contextOf(value, vars) {
  const local = { ...vars }
  if (value.id != null) local.id = String(value.id)
  if (typeof value.name === "string") local.name = value.name
  return local
}

/**
 * One walker for every pack schema.json. Structural rules (type, presence,
 * enum, bounds, uniqueness) live in the schema. A sync script keeps a
 * validatePack only for rules that compare two fields, or a field against
 * another pack.
 */
export function validateAgainstSchema(value, schema) {
  const issues = []
  visit(value, schema && typeof schema === "object" ? schema : {}, issues, {})
  return { ok: issues.length === 0, issues }
}

export function loadPackSchema(packDir) {
  return JSON.parse(fs.readFileSync(path.join(packDir, "schema.json"), "utf8"))
}

function visit(value, schema, issues, vars) {
  const type = schema.type
  if (type === "object") return visitObject(value, schema, issues, vars)
  if (type === "array") return visitArray(value, schema, issues, vars)
  if (type === "string") return visitString(value, schema, issues, vars)
  if (type === "boolean") return visitBoolean(value, schema, issues, vars)
  if (type === "integer") return visitInteger(value, schema, issues, vars)
  if (type === "present") return visitPresent(value, schema, issues, vars)
  return false
}

function visitObject(value, schema, issues, vars) {
  if (schema.emptyIfNotObject === true && !isPlainObject(value)) value = {}
  if (!isPlainObject(value)) {
    issues.push(fill(schema.missing, vars))
    return true
  }
  const local = contextOf(value, vars)
  if (schema.minProperties != null && Object.keys(value).length < schema.minProperties) {
    issues.push(fill(schema.empty || schema.missing, local))
    if (schema.abort === true) return true
  }
  const props = schema.properties || {}
  for (const prop of Object.keys(props)) {
    const child = props[prop]
    const present =
      Object.prototype.hasOwnProperty.call(value, prop) && value[prop] != null
    if (!present) {
      if (child.optional === true) continue
      issues.push(fill(child.absent || child.missing, { ...local, prop }))
      if (child.abort === true) return true
      continue
    }
    const childVars = {
      ...local,
      prop,
      value: value[prop],
      json: jsonText(value[prop]),
    }
    const stop = visit(value[prop], child, issues, childVars)
    if (stop === true && child.abort === true) return true
  }
  if (schema.map) {
    for (const key of Object.keys(value)) {
      if (Object.prototype.hasOwnProperty.call(props, key)) continue
      const keyVars = { ...local, key, value: value[key], json: jsonText(value[key]) }
      if (schema.keyPattern && !new RegExp(schema.keyPattern).test(key)) {
        issues.push(fill(schema.keyPatternMessage, keyVars))
      }
      visit(value[key], schema.map, issues, keyVars)
    }
  }
  return false
}

function visitArray(value, schema, issues, vars) {
  if (!Array.isArray(value)) {
    issues.push(fill(schema.missing, vars))
    return schema.abort === true
  }
  if (schema.minItems != null && value.length < schema.minItems) {
    issues.push(fill(schema.empty || schema.missing, vars))
    return schema.abort === true
  }
  const unique = schema.unique
  const seen = {}
  for (let i = 0; i < value.length; i++) {
    const item = value[i]
    const itemVars = { ...vars, index: i, value: item, json: jsonText(item) }
    if (isPlainObject(item) && item.id != null) itemVars.id = String(item.id)
    const stop = schema.items ? visit(item, schema.items, issues, itemVars) : false
    if (stop === true) continue
    if (!unique || !isPlainObject(item)) continue
    for (const field of Object.keys(unique)) {
      const raw = item[field]
      if (typeof raw !== "string" || raw === "") continue
      if (seen[field] && seen[field][raw]) {
        issues.push(fill(unique[field], { ...itemVars, value: raw }))
      }
      if (!seen[field]) seen[field] = {}
      seen[field][raw] = true
    }
  }
  if (typeof schema.uniqueItems === "string") {
    const seenItem = {}
    for (const item of value) {
      if (typeof item !== "string" || item === "") continue
      if (seenItem[item]) {
        issues.push(fill(schema.uniqueItems, { ...vars, value: item }))
      }
      seenItem[item] = true
    }
  }
  return false
}

function visitString(value, schema, issues, vars) {
  if (typeof value !== "string") {
    issues.push(fill(schema.missing, vars))
    return schema.abort === true
  }
  const text = schema.trim === true ? value.trim() : value
  if (schema.minLength != null && text.length < schema.minLength) {
    issues.push(fill(schema.missing, vars))
    return true
  }
  if (schema.pattern && !new RegExp(schema.pattern).test(text)) {
    issues.push(fill(schema.patternMessage || schema.missing, { ...vars, json: jsonText(value) }))
    return true
  }
  if (schema.patternNot && new RegExp(schema.patternNot).test(value)) {
    issues.push(fill(schema.patternNotMessage || schema.missing, vars))
    return true
  }
  if (schema.enum && schema.enum.indexOf(value) < 0) {
    issues.push(fill(schema.enumMessage || schema.missing, { ...vars, value }))
  }
  return false
}

function visitBoolean(value, schema, issues, vars) {
  if (typeof value !== "boolean") issues.push(fill(schema.missing, vars))
  return false
}

function visitInteger(value, schema, issues, vars) {
  const floor = schema.minimum == null ? 0 : schema.minimum
  const whole =
    typeof value === "number" && isFinite(value) && value % 1 === 0 && value >= floor
  if (!whole) issues.push(fill(schema.missing, vars))
  return false
}

function visitPresent(value, schema, issues, vars) {
  if (value == null || value === "") issues.push(fill(schema.missing, vars))
  return false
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
