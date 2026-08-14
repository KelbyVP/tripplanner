/**
 * Rebuild a stored caption prompt and compare the hash (Brief 09).
 * Does not claim bit-identical model output.
 *
 *   node tools/caption-reproduce.mjs --id <caption_id>
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  reproduceCheck,
  rebuildPrompt,
  parseReviewFlags,
} from "./caption-review-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const voice = require(join(root, "pb", "pb_hooks", "caption_voice_pack.js"))

async function main() {
  const flags = parseReviewFlags(process.argv.slice(2))
  const id = flags.id || flags.approve
  if (!id) {
    console.error("FAIL caption-reproduce: --id required")
    process.exit(1)
  }
  const pb = await connectAdmin()
  const row = await pb.collection("captions").getOne(id)
  let context = {}
  try {
    context = row.facts_json ? JSON.parse(row.facts_json) : {}
  } catch (err) {
    context = {}
  }
  const prompt = rebuildPrompt(row, context, voice, [])
  const result = reproduceCheck(row, prompt)
  if (!result.ok) {
    console.error(
      "FAIL caption-reproduce expected=" + result.expected + " stored=" + result.stored
    )
    process.exit(1)
  }
  console.log("OK caption-reproduce " + id)
}

runCli(import.meta.url, main)
