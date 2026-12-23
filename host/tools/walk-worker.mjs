/**
 * Walk worker.
 *   node host/tools/walk-worker.mjs --max-walks 9
 *   node host/tools/walk-worker.mjs --max-walks 1 --provider fake
 * --provider defaults to geodesic, the deterministic derivation. The retired
 * ollama-local model runs only when a person types --provider ollama-local.
 * One pass, then exit. --interval-seconds N>0 loops.
 *
 * Run by hand. There is no scheduled task and no register-walk-worker.ps1: the
 * whole job is nine rows, once.
 */
import { getProvider } from "./walk-providers/index.mjs"
import {
  processQueue,
  parseWalkWorkerFlags,
  claimableFilter,
  shouldContinueLoop,
} from "./walk-worker-lib.mjs"
import {
  logQueueResult,
  runCli,
  runWorkerMain,
  connectAdminOrWorker,
} from "./artwork-cli-bootstrap.mjs"

async function runPass(flags, got, pb) {
  const now = new Date()
  const rows = await pb.collection("walks").getFullList({
    filter: claimableFilter(now),
  })
  const result = await processQueue({
    rows,
    provider: { id: got.id, generate: got.generate },
    now,
    maxWalks: flags.maxWalks,
    leaseMinutes: flags.leaseMinutes,
    updateRow: async (id, patch) => {
      await pb.collection("walks").update(id, patch)
    },
    getRow: async (id) => pb.collection("walks").getOne(id),
  })
  logQueueResult(result, got.id)
}

runCli(import.meta.url, () =>
  runWorkerMain({
    argv: process.argv.slice(2),
    label: "walk-worker",
    parseFlags: parseWalkWorkerFlags,
    getProvider,
    shouldContinueLoop,
    runPass,
    connect: connectAdminOrWorker,
  })
)
