/**
 * Export approved captions into client/assets/captions (Brief 09).
 *   node host/tools/export-caption-bundle.mjs
 *   node host/tools/export-caption-bundle.mjs --dry-run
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
import { repoRoot } from "./lib/repo-root.mjs"

const root = repoRoot()

async function main() {
  const dryRun = process.argv.includes("--dry-run")
  const fromItinerary = process.argv.includes("--from-itinerary")
  const dest = path.join(root, "client", "assets", "captions", "captions_manifest.json")
  if (fromItinerary) {
    const built = rowsFromEscapeItinerary()
    if (!built.ok) {
      console.error("FAIL export-caption-bundle: " + built.error)
      process.exit(1)
    }
    const existing = readExistingManifest(dest)
    const plan = planCaptionExport({
      approved: built.rows,
      published: [],
      existingManifest: existing,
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
  const result = await runExport({ pb, destPath: dest, dryRun })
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
