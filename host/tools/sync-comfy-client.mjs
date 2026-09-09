/**
 * Verify (and optionally rewrite) the vendored comfy-client copy.
 *
 * The source of truth is D:\projects\kvp-shared\ai\js\comfy-client\comfy-client.js.
 * TripPlanner keeps a vendored copy at kit/vendor/comfy-client.cjs, because
 * a PocketBase hook loads plain files and cannot resolve an external package,
 * and both applications must hold the same text.
 *
 * The hash, the generated header, the check and the `--write` flag live in
 * host/tools/lib/vendor-sync.mjs, shared with sync-core-kernel.mjs. This file
 * is the comfy-client half: which file, and what it is called.
 *
 * Usage:
 *   node host/tools/sync-comfy-client.mjs
 *   node host/tools/sync-comfy-client.mjs --write
 *
 * Set KVP_SHARED_ROOT to point at another checkout of the shared tree.
 */
import path from "node:path"

import { repoRoot } from "./lib/repo-root.mjs"
import {
  checkFiles,
  isEntry,
  renderVendored as render,
  runVendorSync,
  sharedRoot,
  writeFiles,
} from "./lib/vendor-sync.mjs"

export { HEADER_END, normalizeText, parseVendored, sourceHash } from "./lib/vendor-sync.mjs"

export const BANNER = "sync-comfy-client"
export const REGENERATE_COMMAND = "node host/tools/sync-comfy-client.mjs --write"
export const SOURCE_LABEL = "kvp-shared/ai/js/comfy-client/comfy-client.js"

export function defaultPaths() {
  return {
    sourcePath: path.join(sharedRoot(), "ai", "js", "comfy-client", "comfy-client.js"),
    targetPath: path.join(repoRoot(), "kit", "vendor", "comfy-client.cjs"),
  }
}

function fileFrom(paths) {
  const p = paths || defaultPaths()
  return [{ sourcePath: p.sourcePath, targetPath: p.targetPath, label: SOURCE_LABEL }]
}

export function checkTarget(paths) {
  const result = checkFiles(fileFrom(paths))
  return { ok: result.ok, issues: result.issues, sourceHash: result.setHash }
}

export function writeVendored(paths) {
  writeFiles(fileFrom(paths), { regenerate: REGENERATE_COMMAND })
}

/**
 * The engine's renderer with comfy-client's own defaults filled in, so a
 * caller that passes no options still gets a header naming this tool.
 */
export function renderVendored(sourceText, opts) {
  const options = opts || {}
  return render(sourceText, {
    label: options.label || SOURCE_LABEL,
    regenerate: options.regenerate || REGENERATE_COMMAND,
  })
}

export function runSync(opts) {
  const options = opts || {}
  return runVendorSync({
    banner: BANNER,
    regenerate: REGENERATE_COMMAND,
    files: fileFrom(options.paths),
    write: options.write,
    log: options.log,
    error: options.error,
  })
}

export function isMainModule(argv) {
  return isEntry(argv, import.meta.url)
}

if (isMainModule(process.argv)) {
  process.exit(runSync({ write: process.argv.includes("--write") }))
}
