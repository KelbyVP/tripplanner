/**
 * After a worker queue pass, export approved/published art and stamp the fixture.
 * Does not approve or request rows.
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import {
  runExport as defaultRunExport,
  writeStampedFixture as defaultWriteStampedFixture,
} from "./export-artwork-bundle-lib.mjs"
import { convertToDeliverWebp } from "./artwork-convert-image.mjs"
import { repoRoot } from "./lib/repo-root.mjs"
import { andScope, requireScope } from "./lib/export-of.mjs"

const root = repoRoot()

export const DEFAULT_DEST_DIR = path.join(root, "client", "assets", "artwork")
export const DEFAULT_FIXTURE_PATH = path.join(
  root,
  "client",
  "fixtures",
  "escape_day6.json"
)

function issueList(err) {
  return [String(err && err.message ? err.message : err)]
}

/**
 * Will this pass actually write a client artifact?
 *
 * The skip rule, held once. `exportAfterQueue` reads it to decide whether to
 * export at all, and `artwork-worker.mjs` reads it to decide whether the run
 * has to name a scope. Held twice, the two drifted immediately: the worker
 * demanded `--scope` on every pass while this helper skipped the whole export
 * on `--dry-run`, so the registered scheduled task - which runs `--dry-run`
 * with no scope, leasing and rendering but writing no artifact - exited 2 after
 * every pass.
 */
export function exportWillRun({ processed, dryRun } = {}) {
  if (dryRun) return false
  return Number(processed) >= 1
}

/**
 * The scope a worker pass will export under, or a refusal.
 *
 * The worker EXPORTS after a pass, so it carries the standalone exporter's I6
 * obligation: name the scope (TDD step 2.6, gap C17a). It carries it only on a
 * pass that will actually export. `--dry-run` leases, renders and approves but
 * writes no client artifact, and that is precisely how the registered
 * scheduled task runs - `register-artwork-worker.ps1` passes
 * `--max-images 20 --provider sdxl-comfyui --dry-run` and no `--scope` - so a
 * demand on every pass exited 2 after every render, and `process.exit` skips
 * the `finally` that stops ComfyUI.
 *
 * It lives here rather than in `artwork-worker.mjs` for the reason TDD step
 * 2.3 moved every lifecycle body out of its `.pb.js`: a decision inside a CLI
 * entry point is a decision no coverage run measures, because nothing may
 * import that module without dragging the provider registry in with it.
 */
export function scopeForPass(argv, processed, opts) {
  const args = argv || []
  const dryRun = args.includes("--dry-run")
  if (!exportWillRun({ processed, dryRun })) {
    return { ok: true, scope: "", dryRun }
  }
  const scoped = requireScope(args, "artwork-worker.mjs")
  if (!scoped.ok) {
    const watcherRows = opts && Array.isArray(opts.watcherRows) ? opts.watcherRows : null
    if (watcherRows) {
      const scopes = [...new Set(watcherRows.map((r) => String((r && r.scope) || "").trim()).filter(Boolean))]
      return { ok: true, scope: scopes[0] || "", scopes, dryRun: false }
    }
    return { ok: false, error: scoped.error, dryRun }
  }
  return { ok: true, scope: scoped.scope, dryRun }
}

export async function exportAfterQueue({
  processed,
  dryRun,
  pb,
  destDir,
  fixturePath,
  convertImage,
  downloadImage,
  runExport,
  writeStampedFixture,
  scope,
} = {}) {
  if (!exportWillRun({ processed, dryRun })) {
    return { ok: true, skipped: true }
  }
  const scopeList = Array.isArray(arguments[0] && arguments[0].scopes)
    ? arguments[0].scopes.filter((s) => String(s || "").trim())
    : []
  if (!String(scope || "").trim() && scopeList.length === 0) {
    return { ok: false, issues: ["export after queue requires a scope (I6)"] }
  }
  if (scopeList.length > 1) {
    for (const oneScope of scopeList) {
      const sub = await exportAfterQueue({
        ...arguments[0],
        scope: oneScope,
        scopes: undefined,
      })
      if (!sub.ok) return sub
    }
    return { ok: true }
  }
  scope = String(scope || scopeList[0] || "").trim()
  const dest = destDir || DEFAULT_DEST_DIR
  const fixture = fixturePath || DEFAULT_FIXTURE_PATH
  const exportImpl = runExport || defaultRunExport
  const stampImpl = writeStampedFixture || defaultWriteStampedFixture
  try {
    const result = await exportImpl({
      pb,
      scope,
      destDir: dest,
      dryRun: false,
      downloadImage,
      convertImage: convertImage || convertToDeliverWebp,
    })
    if (!result || !result.ok) {
      return {
        ok: false,
        issues: (result && result.issues) || ["export failed"],
      }
    }
    const days = await pb.collection("days").getFullList({
      filter: andScope("", scope),
    })
    const live = await pb.collection("artworks").getFullList({
      filter: andScope('status = "published" || status = "approved"', scope),
    })
    const occasions = await pb.collection("occasions").getFullList({
      filter: andScope("", scope),
    })
    const stamped = stampImpl(fixture, days, live, occasions)
    if (stamped && stamped.ok === false) {
      return { ok: false, issues: [stamped.error || "fixture stamp failed"] }
    }
    return { ok: true, export: result, stamped }
  } catch (err) {
    return { ok: false, issues: issueList(err) }
  }
}
