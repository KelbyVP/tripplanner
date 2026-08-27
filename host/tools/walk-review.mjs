/**
 * Review walk rows.
 *   node host/tools/walk-review.mjs --summary
 *   node host/tools/walk-review.mjs --list
 *   node host/tools/walk-review.mjs --approve <id>
 *   node host/tools/walk-review.mjs --reject <id> --note "<reason>"
 *
 * There is no --walk/--taxi override on approve. Correcting a number is a
 * reject with a note and a re-request.
 */
import { reviewCommand, parseReviewFlags } from "./walk-review-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const flags = parseReviewFlags(process.argv.slice(2))
  const pb = await connectAdmin()
  const result = await reviewCommand(pb, flags)
  if (!result.ok) {
    console.error("FAIL walk-review: " + result.error)
    process.exit(1)
  }
  if (result.text) console.log(result.text)
  else if (result.listed) {
    for (const item of result.listed) console.log(item.lines.join("\n"))
  } else if (result.row) {
    console.log("OK walk-review " + result.row.id + " " + result.row.status)
  }
}

runCli(import.meta.url, main)
