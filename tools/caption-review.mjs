/**
 * Review caption rows (Brief 09).
 */
import { reviewCommand, parseReviewFlags } from "./caption-review-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const flags = parseReviewFlags(process.argv.slice(2))
  const pb = await connectAdmin()
  const result = await reviewCommand(pb, flags)
  if (!result.ok) {
    console.error("FAIL caption-review: " + result.error)
    process.exit(1)
  }
  if (result.text) console.log(result.text)
  else if (result.rows) {
    for (const row of result.rows) {
      console.log(row.id + " " + row.subject_key + " " + (row.text || ""))
    }
  } else if (result.row) {
    console.log("OK caption-review " + result.row.id + " " + result.row.status)
  }
}

runCli(import.meta.url, main)
