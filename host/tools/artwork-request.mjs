/**
 * Create requested artwork rows (Brief 08).
 *   node host/tools/artwork-request.mjs --subject days:<id> --role postcard --as <users id>
 *   node host/tools/artwork-request.mjs --trip <id> --as <users id>
 *   node host/tools/artwork-request.mjs --subject days:<id> --role postcard --retry
 */
import { requestArtwork, parseRequestFlags, resolveCreatedBy } from "./artwork-request-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const flags = parseRequestFlags(process.argv.slice(2))
  const actor = resolveCreatedBy(flags, process.env)
  if (!actor.ok) {
    console.error("FAIL artwork-request: " + actor.error)
    process.exit(1)
  }
  const pb = await connectAdmin()
  const result = await requestArtwork(pb, flags, actor.createdBy)
  if (!result.ok) {
    console.error("FAIL artwork-request: " + result.error)
    process.exit(1)
  }
  const rows = result.rows || (result.row ? [result.row] : [])
  for (const row of rows) {
    console.log("OK artwork-request " + row.id + " " + row.subject_key)
  }
  for (const skip of result.skipped || []) {
    const mark = skip.id || skip.dayId || skip.subject_key || "stop"
    console.log("SKIP artwork-request " + mark + " live")
  }
}

runCli(import.meta.url, main)
