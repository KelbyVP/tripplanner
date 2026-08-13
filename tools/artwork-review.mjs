/**
 * Review artwork rows (Brief 08).
 */
import { reviewCommand, parseReviewFlags } from "./artwork-review-lib.mjs"
import { downloadArtworkImage } from "./export-artwork-bundle-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const flags = parseReviewFlags(process.argv.slice(2))
  const pb = await connectAdmin()
  const result = await reviewCommand(pb, flags, {
    download: downloadArtworkImage,
  })
  if (!result.ok) {
    console.error("FAIL artwork-review: " + result.error)
    process.exit(1)
  }
  if (result.text) console.log(result.text)
  else if (result.listed) {
    for (const item of result.listed) {
      const row = item.row
      const extra = item.error ? " ERROR " + item.error : ""
      console.log(row.id + " " + row.subject_key + " " + row.role + extra)
    }
  } else if (result.rows) {
    for (const row of result.rows) {
      console.log(row.id + " " + row.subject_key + " " + row.role)
    }
  } else if (result.row) {
    console.log("OK artwork-review " + result.row.id + " " + result.row.status)
  }
}

runCli(import.meta.url, main)
