/**
 * Verify (and optionally rewrite) every vendored kvp-shared C++ library.
 *
 * TDD 01 Phase 5. The source of truth is the kvp-shared checkout beside this
 * repo; TripPlanner vendors instead of adding it to the build, because
 * `.github/workflows/ci.yml` is a bare `actions/checkout@v4` and the product
 * gate has to stay green from a bare clone.
 *
 * There is one tool for N libraries, not one tool per library: the table lives
 * in `lib/vendor-sync.mjs` as `LIBRARIES`, and adding a library is a row.
 *
 * Usage:
 *   node host/tools/sync-vendored.mjs                 # check every library
 *   node host/tools/sync-vendored.mjs store --write   # rewrite one
 *   node host/tools/sync-vendored.mjs --write         # rewrite every one
 *
 * Set KVP_SHARED_ROOT to point at another checkout of the shared tree.
 */
import {
  LIBRARIES,
  isEntry,
  libraryBanner,
  libraryFiles,
  libraryRegenerate,
  runVendorSync,
} from "./lib/vendor-sync.mjs"

/** Library names and the --write flag, from a raw argv tail. */
export function parseArgs(argv) {
  const rest = (argv || []).slice(2)
  return {
    write: rest.includes("--write"),
    only: rest.filter((a) => !a.startsWith("--")),
  }
}

/**
 * Checks (or rewrites) each named library, or every library when none is named.
 *
 * A failing library does not stop the rest. A run that stopped at the first
 * failure would hide a second drift behind a first, and the point of the gate
 * is to name every copy that has moved.
 */
export function runSync(opts) {
  const options = opts || {}
  const names = options.only && options.only.length > 0 ? options.only : Object.keys(LIBRARIES)
  const filesFor = options.filesFor || libraryFiles
  let code = 0
  for (const name of names) {
    const one = runVendorSync({
      banner: libraryBanner(name),
      regenerate: libraryRegenerate(name),
      files: filesFor(name),
      write: options.write,
      log: options.log,
      error: options.error,
    })
    if (one !== 0) code = 1
  }
  return code
}

export function isMainModule(argv) {
  return isEntry(argv, import.meta.url)
}

if (isMainModule(process.argv)) {
  process.exit(runSync(parseArgs(process.argv)))
}
