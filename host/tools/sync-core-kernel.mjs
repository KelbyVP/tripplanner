/**
 * Verify (and optionally rewrite) the vendored core-kernel copy.
 *
 * TDD 01 Phase 5 step 5.0. The source of truth is
 * D:\projects\kvp-shared\core-kernel; TripPlanner and Diet are its two
 * consumers, and `models.h` deliberately stays in Diet.
 *
 * Usage:
 *   node host/tools/sync-core-kernel.mjs
 *   node host/tools/sync-core-kernel.mjs --write
 *
 * Set KVP_SHARED_ROOT to point at another checkout of the shared tree.
 */
import path from "node:path"

import { repoRoot } from "./lib/repo-root.mjs"
import { isEntry, runVendorSync, sharedRoot } from "./lib/vendor-sync.mjs"

export const BANNER = "sync-core-kernel"
export const REGENERATE_COMMAND = "node host/tools/sync-core-kernel.mjs --write"

/** Source-relative paths under core-kernel, and where each copy lands. */
const FILES = [
  ["include/kvp/core/result.h", "kit/vendor/core-kernel/kvp/core/result.h"],
  ["include/kvp/core/deviceid.h", "kit/vendor/core-kernel/kvp/core/deviceid.h"],
  ["src/deviceid.cpp", "kit/vendor/core-kernel/src/deviceid.cpp"],
]

export function defaultFiles() {
  const shared = path.join(sharedRoot(), "core-kernel")
  const root = repoRoot()
  return FILES.map(([from, to]) => ({
    sourcePath: path.join(shared, from),
    targetPath: path.join(root, to),
    label: "kvp-shared/core-kernel/" + from,
  }))
}

export function runSync(opts) {
  const options = opts || {}
  return runVendorSync({
    banner: BANNER,
    regenerate: REGENERATE_COMMAND,
    files: options.files || defaultFiles(),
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
