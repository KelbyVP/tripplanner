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
import { requireScope } from "./lib/export-of.mjs"

async function main() {
  const dryRun = process.argv.includes("--dry-run")
  // An export must name the scope it carries (TDD step 2.6, gap C17a). There
  // is no default and no "all scopes": a bundle that merged two would put one
  // traveller's rows in front of another, and that cannot be unseen.
  const scoped = requireScope(process.argv.slice(2), "export-walk-bundle.mjs")
  if (!scoped.ok) {
    console.error("FAIL export-walk-bundle: " + scoped.error)
    process.exit(2)
  }
  const pb = await connectAdmin()
  const result = await runExport({ pb, scope: scoped.scope, destPath: DEST, dryRun })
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
