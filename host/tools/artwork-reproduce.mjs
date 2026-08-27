/**
 * Rebuild a stored prompt and compare the hash (Brief 08 K15).
 *
 *   node host/tools/artwork-reproduce.mjs --id <artwork_id>
 */
import { promptLib, catalog, pack } from "./artwork-hooks.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const idx = process.argv.indexOf("--id")
  const id = idx >= 0 ? process.argv[idx + 1] : ""
  if (!id) {
    console.error("FAIL artwork-reproduce: --id required")
    process.exit(1)
  }
  const pb = await connectAdmin()
  const row = await pb.collection("artworks").getOne(id)
  const spec = catalog.ARTWORK_OF[row.subject_collection]
  if (!spec) {
    console.error("FAIL artwork-reproduce: unknown subject collection")
    process.exit(1)
  }
  const subject = await pb.collection(row.subject_collection).getOne(row.subject_id)
  const style = pack.styles[spec.style]
  const merged = { ...row, ...subject }
  const result = promptLib.reproduceCheck(merged, spec, style, undefined)
  if (!result.ok) {
    console.error(
      "FAIL artwork-reproduce expected=" + result.expected + " stored=" + result.stored
    )
    process.exit(1)
  }
  console.log("OK artwork-reproduce " + id)
}

runCli(import.meta.url, main)
