/**
 * Artwork worker. Runs on dad2023 (Brief 08 K12).
 *   node tools/artwork-worker.mjs --max-images 1
 *   node tools/artwork-worker.mjs --lease-minutes 20 --provider sdxl-comfyui
 *   node tools/artwork-worker.mjs --interval-seconds 30
 * Default is one pass, then exit. --interval-seconds N>0 loops.
 */
import { getProvider } from "./artwork-providers/index.mjs"
import {
  processQueue,
  parseWorkerFlags,
  attachArtworkFile,
  claimableFilter,
  shouldContinueLoop,
} from "./artwork-worker-lib.mjs"
import { connectWorker, runCli } from "./artwork-cli-bootstrap.mjs"
import { convertToDeliverWebp } from "./artwork-convert-image.mjs"
import { exportAfterQueue } from "./artwork-auto-export.mjs"
import { usesComfyProvider } from "./comfy-lifecycle-lib.mjs"
import { runEnsure, runStopWhenIdle } from "./comfy-lifecycle.mjs"

function sleepSeconds(n) {
  return new Promise((resolve) => setTimeout(resolve, n * 1000))
}

async function runPass(flags, got, pb) {
  const now = new Date()
  const rows = await pb.collection("artworks").getFullList({
    filter: claimableFilter(now),
  })
  const comfy = usesComfyProvider(got.id)
  let startedByUs = false
  try {
    if (comfy) {
      const decision = await runEnsure({ hasWork: rows.length > 0 })
      startedByUs = decision.action === "start"
    }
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
    const exported = await exportAfterQueue({
      processed: result.processed,
      dryRun: process.argv.includes("--dry-run"),
      pb,
      convertImage: convertToDeliverWebp,
    })
    if (!exported.ok) {
      console.error(
        "FAIL artwork-worker export: " + (exported.issues || []).join("; ")
      )
      process.exit(1)
    }
  } finally {
    if (comfy) {
      const remaining = await pb.collection("artworks").getFullList({
        filter: claimableFilter(new Date()),
      })
      await runStopWhenIdle({
        startedByUs,
        hasMoreWork: remaining.length > 0,
      })
    }
  }
}

async function main() {
  const flags = parseWorkerFlags(process.argv.slice(2))
  const got = getProvider(flags.providerId)
  if (!got.ok) {
    console.error("FAIL artwork-worker: " + got.error)
    process.exit(1)
  }
  const pb = await connectWorker()
  let passIndex = 0
  const stop = false
  for (;;) {
    await runPass(flags, got, pb)
    if (
      !shouldContinueLoop({
        intervalSeconds: flags.intervalSeconds,
        passIndex,
        stop,
      })
    ) {
      break
    }
    await sleepSeconds(flags.intervalSeconds)
    passIndex += 1
  }
}

runCli(import.meta.url, main)
