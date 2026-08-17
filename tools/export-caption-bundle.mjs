/**
 * Export approved captions into client/assets/captions/<scope> (Brief 09).
 *   node tools/export-caption-bundle.mjs --scope <id>
 *   node tools/export-caption-bundle.mjs --scope <id> --dry-run
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import {
  runExport,
  rowsFromEscapeItinerary,
  planCaptionExport,
  readExistingManifest,
  writeManifest,
} from "./export-caption-bundle-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"
import { parseScopeFlag, requireScope, scopedManifestPath } from "./pipeline/publish.mjs"

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), "..")

export function resolveCaptionExportCli(argv, rootDir) {
  const args = Array.isArray(argv) ? argv : []
  const scope = requireScope(parseScopeFlag(args))
  return {
    scope,
    dryRun: args.includes("--dry-run"),
    fromItinerary: args.includes("--from-itinerary"),
    dest: scopedManifestPath(
      path.join(rootDir || root, "client", "assets", "captions"),
      scope,
      "captions_manifest.json"
    ),
  }
}

export function stampExportScope(rows, scope) {
  return (rows || []).map((row) => ({ ...row, scope: row.scope || scope }))
}

async function main() {
  const { scope, dest, dryRun, fromItinerary } = resolveCaptionExportCli(
    process.argv.slice(2),
    root
  )
  if (fromItinerary) {
    const built = rowsFromEscapeItinerary()
    if (!built.ok) {
      console.error("FAIL export-caption-bundle: " + built.error)
      process.exit(1)
    }
    const existing = readExistingManifest(dest)
    const plan = planCaptionExport({
      approved: stampExportScope(built.rows, scope),
      published: [],
      existingManifest: existing,
      scope,
    })
    if (!plan.ok) {
      console.error(
        "FAIL export-caption-bundle: " + (plan.issues || []).join("; ")
      )
      process.exit(1)
    }
    if (!dryRun) writeManifest(dest, plan)
    console.log(
      "itinerary " +
        Object.keys(plan.entries || {}).length +
        (dryRun ? "  dry-run" : "")
    )
    return
  }
  const pb = await connectAdmin()
  const result = await runExport({ pb, destPath: dest, dryRun, scope })
  if (!result.ok) {
    console.error(
      "FAIL export-caption-bundle: " + (result.issues || [result.error]).join("; ")
    )
    process.exit(1)
  }
  console.log(
    "published " +
      result.published +
      "  superseded " +
      result.superseded +
      (dryRun ? "  dry-run" : "")
  )
}

runCli(import.meta.url, main)
