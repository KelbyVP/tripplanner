/**
 * Artwork worker. Runs on dad2023 (Brief 08 K12).
 *   node tools/artwork-worker.mjs --max-images 1
 *   node tools/artwork-worker.mjs --lease-minutes 20 --provider sdxl-comfyui
 * One pass, then exit.
 */
import { getProvider } from "./artwork-providers/index.mjs"
import {
  processQueue,
  parseWorkerFlags,
  attachArtworkFile,
  claimableFilter,
} from "./artwork-worker-lib.mjs"
import { connectWorker, runCli } from "./artwork-cli-bootstrap.mjs"

async function main() {
  const flags = parseWorkerFlags(process.argv.slice(2))
  const got = getProvider(flags.providerId)
  if (!got.ok) {
    console.error("FAIL artwork-worker: " + got.error)
    process.exit(1)
  }
  const pb = await connectWorker()
  const now = new Date()
  const rows = await pb.collection("artworks").getFullList({
    filter: claimableFilter(now),
  })
  const result = await processQueue({
    rows,
    provider: { id: got.id, generate: got.generate },
    now,
    maxImages: flags.maxImages,
    leaseMinutes: flags.leaseMinutes,
    updateRow: async (id, patch) => {
      await pb.collection("artworks").update(id, patch)
    },
    getRow: async (id) => pb.collection("artworks").getOne(id),
    attachFile: async (id, bytes, fields) => {
      await attachArtworkFile(pb, id, bytes, fields)
    },
  })
  for (const line of result.log) {
    console.log(
      [line.id, line.subject_key || "", got.id, line.seconds || 0, line.result].join(" ")
    )
  }
}

runCli(import.meta.url, main)
