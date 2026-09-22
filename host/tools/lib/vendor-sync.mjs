/**
 * Verify (and optionally rewrite) a vendored copy of a kvp-shared library.
 *
 * TripPlanner vendors instead of adding kvp-shared to the build as a sibling
 * checkout, because `.github/workflows/ci.yml` checks out this repo alone and
 * the product gate has to stay green from a bare clone. The price of a copy is
 * drift, and this engine is the gate against it: a content hash, a generated
 * header on each copy, a `--write` flag, and a nonzero exit on any difference.
 *
 * One engine, N vendored libraries. `sync-comfy-client.mjs` (one file, and its
 * own small API because a PocketBase hook loads it) and `sync-vendored.mjs`
 * (every C++ library in the LIBRARIES table below) are both adapters over this
 * module; neither holds its own hash, header or check.
 */
import fs from "node:fs"
import path from "node:path"
import crypto from "node:crypto"
import { fileURLToPath } from "node:url"

import { repoRoot } from "./repo-root.mjs"

export const HEADER_END = " */"

/** Where the shared checkout lives. Sibling of this repo unless overridden. */
export function sharedRoot() {
  return process.env.KVP_SHARED_ROOT || path.join(repoRoot(), "..", "kvp-shared")
}

/** True when the kvp-shared checkout the drift check reads is on disk. */
export function sharedCheckoutPresent() {
  return fs.existsSync(sharedRoot())
}

function pathIsUnder(child, parent) {
  const root = path.resolve(parent)
  const resolved = path.resolve(child)
  return resolved === root || resolved.startsWith(root + path.sep)
}

/** True when `sourcePath` is inside the configured kvp-shared root. */
export function isSharedSourcePath(sourcePath) {
  return pathIsUnder(sourcePath, sharedRoot())
}

/**
 * Every C++ library TripPlanner vendors from kvp-shared, and the files of each.
 *
 * A library is a ROW, not a tool of its own. Step 5.0 shipped one adapter file
 * per library, which was right while there was one; step 5.1's second library
 * would have made it forty near-identical lines with three strings changed -
 * the shape this repository has paid for twice, and one jscpd reads by body.
 * `host/tools/sync-vendored.mjs` is the single entry point over this table.
 *
 * Keys are the directory name inside kvp-shared AND inside kit/vendor, so a
 * row cannot name one thing and copy another. Values are
 * [source-relative path, repo-relative destination].
 */
export const LIBRARIES = {
  "core-kernel": [
    ["include/kvp/core/result.h", "kit/vendor/core-kernel/kvp/core/result.h"],
    ["include/kvp/core/deviceid.h", "kit/vendor/core-kernel/kvp/core/deviceid.h"],
    ["include/kvp/core/atomicfile.h", "kit/vendor/core-kernel/kvp/core/atomicfile.h"],
    ["include/kvp/core/singleflight.h", "kit/vendor/core-kernel/kvp/core/singleflight.h"],
    ["src/deviceid.cpp", "kit/vendor/core-kernel/src/deviceid.cpp"],
    ["src/atomicfile.cpp", "kit/vendor/core-kernel/src/atomicfile.cpp"],
    ["src/singleflight.cpp", "kit/vendor/core-kernel/src/singleflight.cpp"],
  ],
  store: [
    ["include/kvp/store/keyvaluestore.h", "kit/vendor/store/kvp/store/keyvaluestore.h"],
    ["include/kvp/store/writebatch.h", "kit/vendor/store/kvp/store/writebatch.h"],
    ["include/kvp/store/schema.h", "kit/vendor/store/kvp/store/schema.h"],
    ["include/kvp/store/recordstore.h", "kit/vendor/store/kvp/store/recordstore.h"],
    ["src/schema.cpp", "kit/vendor/store/src/schema.cpp"],
    ["src/recordstore.cpp", "kit/vendor/store/src/recordstore.cpp"],
  ],
  auth: [
    ["include/kvp/auth/secretstore.h", "kit/vendor/auth/kvp/auth/secretstore.h"],
    ["include/kvp/auth/session.h", "kit/vendor/auth/kvp/auth/session.h"],
    ["include/kvp/auth/oauth2.h", "kit/vendor/auth/kvp/auth/oauth2.h"],
    ["src/secretstore.cpp", "kit/vendor/auth/src/secretstore.cpp"],
    ["src/session.cpp", "kit/vendor/auth/src/session.cpp"],
    ["src/oauth2.cpp", "kit/vendor/auth/src/oauth2.cpp"],
  ],
  sync: [
    ["include/kvp/sync/conflictpolicy.h", "kit/vendor/sync/kvp/sync/conflictpolicy.h"],
    ["include/kvp/sync/registry.h", "kit/vendor/sync/kvp/sync/registry.h"],
    ["include/kvp/sync/queue.h", "kit/vendor/sync/kvp/sync/queue.h"],
    ["src/conflictpolicy.cpp", "kit/vendor/sync/src/conflictpolicy.cpp"],
    ["src/registry.cpp", "kit/vendor/sync/src/registry.cpp"],
    ["src/queue.cpp", "kit/vendor/sync/src/queue.cpp"],
  ],
}

/** The banner one library's check prints. */
export function libraryBanner(name) {
  return "sync-" + name
}

/** The command that rewrites one library's vendored copies. */
export function libraryRegenerate(name) {
  return "node host/tools/sync-vendored.mjs " + name + " --write"
}

/** One library's source/destination pairs, resolved against both roots. */
export function libraryFiles(name) {
  const rows = Object.prototype.hasOwnProperty.call(LIBRARIES, name) ? LIBRARIES[name] : null
  if (!rows) {
    throw new Error("no vendored library named " + name + " in LIBRARIES")
  }
  const shared = path.join(sharedRoot(), name)
  const root = repoRoot()
  return rows.map(([from, to]) => ({
    sourcePath: path.join(shared, from),
    targetPath: path.join(root, to),
    label: "kvp-shared/" + name + "/" + from,
  }))
}

/** Hash the text, not the bytes: a CRLF checkout must not read as drift. */
export function normalizeText(text) {
  return String(text == null ? "" : text).replace(/\r\n/g, "\n")
}

export function sourceHash(text) {
  return crypto.createHash("sha256").update(normalizeText(text), "utf8").digest("hex")
}

/** Prefix the library text with the generated header the checker reads back. */
export function renderVendored(sourceText, opts) {
  const body = normalizeText(sourceText)
  const options = opts || {}
  const header = [
    "/**",
    " * @generated VENDORED COPY - DO NOT EDIT THIS FILE.",
    " *",
    " * Source of truth: " + (options.label || "(unnamed)"),
    " * Regenerate:      " + (options.regenerate || "(no command)"),
    " * sha256:          " + sourceHash(body),
    HEADER_END,
  ].join("\n")
  return header + "\n" + body
}

/** Split a vendored file into its generated header and the library text. */
export function parseVendored(text) {
  const src = normalizeText(text)
  const lines = src.split("\n")
  let end = -1
  for (let i = 0; i < lines.length; i++) {
    if (lines[i] === HEADER_END) {
      end = i
      break
    }
  }
  if (end < 0) {
    return { header: "", body: src, hash: "" }
  }
  const header = lines.slice(0, end + 1).join("\n")
  const match = header.match(/sha256:\s*([0-9a-f]{64})/)
  return {
    header,
    body: lines.slice(end + 1).join("\n"),
    hash: match ? match[1] : "",
  }
}

function checkOne(file) {
  const issues = []
  const name = file.label || file.targetPath
  if (!fs.existsSync(file.sourcePath)) {
    issues.push("missing source of truth " + file.sourcePath)
    return { issues, hash: "" }
  }
  const source = normalizeText(fs.readFileSync(file.sourcePath, "utf8"))
  const wanted = sourceHash(source)
  if (!fs.existsSync(file.targetPath)) {
    issues.push("missing vendored copy " + file.targetPath)
    return { issues, hash: wanted }
  }
  const parsed = parseVendored(fs.readFileSync(file.targetPath, "utf8"))
  if (parsed.hash !== wanted) {
    issues.push(
      name + ": content hash diverge: source=" + wanted + " vendored=" + (parsed.hash || "(none)")
    )
  }
  if (parsed.body !== source) {
    issues.push(name + ": body differs from the source of truth: " + file.targetPath)
  }
  return { issues, hash: wanted }
}

/** Check every pair. One bad file fails the set; every issue is reported. */
export function checkFiles(files) {
  const issues = []
  const hashes = []
  for (const file of files || []) {
    const one = checkOne(file)
    for (const issue of one.issues) issues.push(issue)
    if (one.hash) hashes.push(one.hash)
  }
  return { ok: issues.length === 0, issues, setHash: sourceHash(hashes.join("\n")) }
}

/** Rewrite every vendored copy from its source of truth. */
export function writeFiles(files, opts) {
  const options = opts || {}
  for (const file of files || []) {
    const source = normalizeText(fs.readFileSync(file.sourcePath, "utf8"))
    fs.mkdirSync(path.dirname(file.targetPath), { recursive: true })
    fs.writeFileSync(
      file.targetPath,
      renderVendored(source, { label: file.label, regenerate: options.regenerate }),
      "utf8"
    )
  }
}

/**
 * Bare-clone half of the gate: the sibling is absent, so the stamped
 * vendored copies are what the product actually ships. A missing or
 * unhashed copy is still a failure.
 */
function checkVendoredOnly(files, sinks) {
  const issues = []
  const hashes = []
  for (const file of files || []) {
    if (!fs.existsSync(file.targetPath)) {
      issues.push("missing vendored copy " + file.targetPath)
      continue
    }
    const parsed = parseVendored(fs.readFileSync(file.targetPath, "utf8"))
    if (!parsed.hash || parsed.hash.length !== 64) {
      issues.push("vendored copy has no generated hash: " + (file.label || file.targetPath))
      continue
    }
    hashes.push(parsed.hash)
  }
  if (issues.length > 0) {
    sinks.error("FAIL " + sinks.banner + ": vendored copy unusable on a bare clone")
    for (const issue of issues) sinks.error("  " + issue)
    return 1
  }
  sinks.log(
    "OK " + sinks.banner + " files=" + files.length + " sha256=" + sourceHash(hashes.join("\n")).slice(0, 12)
  )
  return 0
}

/**
 * Entry point every adapter shares. Returns a process exit code.
 * An empty file list is a failure, not a vacuous pass.
 */
export function runVendorSync(opts) {
  const options = opts || {}
  const files = options.files || []
  const log = options.log || console.log
  const error = options.error || console.error
  const banner = options.banner || "vendor-sync"

  if (files.length === 0) {
    error("FAIL " + banner + ": no files to check")
    return 1
  }
  const missing = files.filter((f) => !fs.existsSync(f.sourcePath))
  if (missing.length > 0) {
    // A bare clone has no sibling. The vendored copies are the product; the
    // sibling is how a machine that HAS kvp-shared detects drift. CI is a
    // bare `actions/checkout@v4`. --write still needs the source.
    const bare =
      missing.length === files.length &&
      files.every((f) => isSharedSourcePath(f.sourcePath)) &&
      !sharedCheckoutPresent()
    if (bare && !options.write) {
      return checkVendoredOnly(files, { banner, log, error })
    }
    for (const f of missing) error("FAIL " + banner + ": missing source of truth " + f.sourcePath)
    return 1
  }
  if (options.write) {
    writeFiles(files, { regenerate: options.regenerate })
  }
  const result = checkFiles(files)
  if (!result.ok) {
    error("FAIL " + banner + ": vendored copy drifted from the source of truth")
    for (const issue of result.issues) error("  " + issue)
    return 1
  }
  log("OK " + banner + " files=" + files.length + " sha256=" + result.setHash.slice(0, 12))
  return 0
}

/** True when `argv` says the file at `moduleUrl` is the entry script. */
export function isEntry(argv, moduleUrl) {
  const entry = argv && argv[1]
  if (!entry) return false
  return path.resolve(entry) === fileURLToPath(moduleUrl)
}
