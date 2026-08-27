/**
 * Export approved walk rows into client/assets/leaveby.
 *
 *   node host/tools/export-walk-bundle.mjs
 *   node host/tools/export-walk-bundle.mjs --dry-run
 *
 * Reads TP_URL / TP_ADMIN_EMAIL / TP_ADMIN_PASSWORD like every other asset
 * tool. It writes one file in the working tree and nothing to any server other
 * than the status column of the rows it publishes.
 */
import { DEST, runExport } from "./export-walk-bundle-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const dryRun = process.argv.includes("--dry-run")
  const pb = await connectAdmin()
  const result = await runExport({ pb, destPath: DEST, dryRun })
  if (!result.ok) {
    console.error("FAIL export-walk-bundle: " + (result.issues || []).join("; "))
    process.exit(1)
  }
  console.log(
    "ports " +
      Object.keys(result.by_port || {}).length +
      "  published " +
      result.published +
      "  superseded " +
      result.superseded +
      "  bundle " +
      result.bundle_version +
      (dryRun ? "  dry-run" : "")
  )
}

runCli(import.meta.url, main)
