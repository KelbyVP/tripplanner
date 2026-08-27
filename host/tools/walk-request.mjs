/**
 * Create requested walk rows.
 *   node host/tools/walk-request.mjs --subject days:<id> --as <users id>
 *   node host/tools/walk-request.mjs --trip <id> --as <users id>
 *   node host/tools/walk-request.mjs --trip <id> --limit 1
 *
 * A trip pass targets the trip's PORT days only. Embark and disembark carry a
 * country, so the engine enqueues them; this tool does not, or every pass would
 * re-create the two rows a reviewer rejected.
 */
import { requestWalk, parseWalkFlags, resolveCreatedBy } from "./walk-request-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const flags = parseWalkFlags(process.argv.slice(2))
  const actor = resolveCreatedBy(flags, process.env)
  if (!actor.ok) {
    console.error("FAIL walk-request: " + actor.error)
    process.exit(1)
  }
  const pb = await connectAdmin()
  const result = await requestWalk(pb, flags, actor.createdBy)
  if (!result.ok) {
    console.error("FAIL walk-request: " + result.error)
    process.exit(1)
  }
  for (const row of result.rows || []) {
    console.log("OK walk-request " + row.id + " " + row.subject_key)
  }
  for (const skip of result.skipped || []) {
    console.log("SKIP walk-request " + (skip.id || skip.subject_key) + " live")
  }
}

runCli(import.meta.url, main)
