/**
 * Export approved artwork into client/assets/artwork (Brief 08).
 *   node host/tools/export-artwork-bundle.mjs
 *   node host/tools/export-artwork-bundle.mjs --dry-run
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import {
  runExport,
  downloadArtworkImage,
  writeStampedFixture,
} from "./export-artwork-bundle-lib.mjs"
import { convertToDeliverWebp } from "./artwork-convert-image.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const root = repoRoot()

async function main() {
  const dryRun = process.argv.includes("--dry-run")
  const dest = path.join(root, "client", "assets", "artwork")
  const fixturePath = path.join(root, "client", "fixtures", "escape_day6.json")
  const pb = await connectAdmin()
  const result = await runExport({
    pb,
    destDir: dest,
    dryRun,
    downloadImage: (row) => downloadArtworkImage(pb, row),
    convertImage: convertToDeliverWebp,
  })
  if (!result.ok) {
    console.error(
      "FAIL export-artwork-bundle: " + (result.issues || []).join("; ")
    )
    process.exit(1)
  }
  if (!dryRun) {
    const days = await pb.collection("days").getFullList()
    const live = await pb.collection("artworks").getFullList({
      filter: 'status = "published" || status = "approved"',
    })
    const stamped = writeStampedFixture(fixturePath, days, live)
    if (stamped && stamped.ok === false) {
      console.error("FAIL export-artwork-bundle fixture: " + stamped.error)
      process.exit(1)
    }
  }
  console.log(
    "published " +
      result.published +
      "  superseded " +
      result.superseded +
      "  removed " +
      result.removed
  )
}

runCli(import.meta.url, main)
