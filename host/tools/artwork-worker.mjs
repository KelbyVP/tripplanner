/**
 * Artwork worker. Runs on dad2023 (Brief 08 K12).
 *   node host/tools/artwork-worker.mjs --max-images 1
 *   node host/tools/artwork-worker.mjs --lease-minutes 20 --provider sdxl-comfyui
 *   node host/tools/artwork-worker.mjs --interval-seconds 30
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
import { logQueueResult, runCli, runWorkerMain } from "./artwork-cli-bootstrap.mjs"
import { convertToDeliverWebp } from "./artwork-convert-image.mjs"
import { exportAfterQueue, scopeForPass } from "./artwork-auto-export.mjs"
import { usesComfyProvider } from "./comfy-lifecycle-lib.mjs"
import { runEnsure, runStopWhenIdle } from "./comfy-lifecycle.mjs"

export async function runPass(flags, got, pb, opts = {}) {
  // The CLI exits with the code; asset-watch passes a fail that throws, so a
  // bad pass never takes the long-lived watcher down.
  const fail = opts.fail || ((code, msg) => {
    console.error(msg)
    process.exit(code)
  })
  const argv = opts.argv || process.argv.slice(2)
  const now = new Date()
  const rows = await pb.collection("artworks").getFullList({
    filter: claimableFilter(now),
  })
  const comfy = usesComfyProvider(got.id)
  try {
    if (comfy) await runEnsure({ hasWork: rows.length > 0 })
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
    logQueueResult(result, got.id)
    // The scope obligation, and the rule for which passes carry it, live in
    // artwork-auto-export.mjs beside the export they guard (TDD step 2.6). This
    // file stays a CLI: nothing decided here is invisible to the gate.
    const scoped = scopeForPass(
      argv,
      result.processed,
      opts.watcher ? { watcherRows: rows } : undefined
    )
    if (!scoped.ok) {
      fail(2, "FAIL artwork-worker: " + scoped.error)
      return
    }
    const exported = await exportAfterQueue({
      processed: result.processed,
      dryRun: scoped.dryRun,
      pb,
      scope: scoped.scope,
      scopes: scoped.scopes,
      convertImage: convertToDeliverWebp,
    })
    if (!exported.ok) {
      fail(1, "FAIL artwork-worker export: " + (exported.issues || []).join("; "))
    }
  } finally {
    if (comfy) await runStopWhenIdle()
  }
}

runCli(import.meta.url, () =>
  runWorkerMain({
    argv: process.argv.slice(2),
    label: "artwork-worker",
    parseFlags: parseWorkerFlags,
    getProvider,
    shouldContinueLoop,
    runPass,
  })
)
