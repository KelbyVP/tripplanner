/**
 * Create requested caption rows (Brief 09).
 *   node host/tools/caption-request.mjs --subject days:<id> --as <users id>
 *   node host/tools/caption-request.mjs --subject days:<id> --override "We sat on the rail."
 *   node host/tools/caption-request.mjs --trip <id> --as <users id>
 */
import { requestCaption, parseCaptionFlags, resolveCreatedBy } from "./caption-request-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const flags = parseCaptionFlags(process.argv.slice(2))
  const actor = resolveCreatedBy(flags, process.env)
  if (!actor.ok) {
    console.error("FAIL caption-request: " + actor.error)
    process.exit(1)
  }
  const pb = await connectAdmin()
  const result = await requestCaption(pb, flags, actor.createdBy)
  if (!result.ok) {
    console.error("FAIL caption-request: " + result.error)
    process.exit(1)
  }
  const rows = result.rows || []
  for (const row of rows) {
    console.log("OK caption-request " + row.id + " " + row.subject_key)
  }
  for (const skip of result.skipped || []) {
    const mark = skip.id || skip.subject_key || "day"
    console.log("SKIP caption-request " + mark)
  }
}

runCli(import.meta.url, main)
