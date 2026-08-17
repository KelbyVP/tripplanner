/**
 * Export approved artwork into client/assets/artwork/<scope> (Brief 08).
 *   node tools/export-artwork-bundle.mjs --scope <id>
 *   node tools/export-artwork-bundle.mjs --scope <id> --dry-run
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import {
  runExport,
  downloadArtworkImage,
  writeStampedFixture,
  scopedStampInputs,
} from "./export-artwork-bundle-lib.mjs"
import { convertToDeliverWebp } from "./artwork-convert-image.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"
import { parseScopeFlag, requireScope, scopedDestDir } from "./pipeline/publish.mjs"

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), "..")

export function resolveArtworkExportCli(argv, rootDir) {
  const scope = requireScope(parseScopeFlag(argv))
  return {
    scope,
    dryRun: Array.isArray(argv) && argv.includes("--dry-run"),
    dest: scopedDestDir(path.join(rootDir || root, "client", "assets", "artwork"), scope),
  }
}

async function main() {
  const { scope, dest, dryRun } = resolveArtworkExportCli(process.argv.slice(2), root)
  const fixturePath = path.join(root, "client", "fixtures", "escape_day6.json")
  const pb = await connectAdmin()
  const result = await runExport({
    pb,
    destDir: dest,
    dryRun,
    scope,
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
    const rawDays = await pb.collection("days").getFullList()
    const live = await pb.collection("artworks").getFullList({
      filter: 'status = "published" || status = "approved"',
    })
    const stampedRows = scopedStampInputs(rawDays, live, scope)
    const stamped = writeStampedFixture(
      fixturePath,
      stampedRows.days,
      stampedRows.artworks
    )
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
