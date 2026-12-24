/**
 * Queued pre-trip ComfyUI garment try-on worker.
 *
 * Checks `likeness_consents` (falling back to `travelers.likeness_consent`)
 * before generating any personal garment try-on plate.
 */
import { getProvider } from "./artwork-providers/index.mjs"
import { attachArtworkFile } from "./artwork-worker-lib.mjs"
import {
  connectAdminOrWorker,
  logQueueResult,
  runCli,
  runWorkerMain,
} from "./artwork-cli-bootstrap.mjs"
import { usesComfyProvider } from "./comfy-lifecycle-lib.mjs"
import { runEnsure, runStopWhenIdle } from "./comfy-lifecycle.mjs"
import {
  claimableFilter,
  isTryonRow,
  parseTryonWorkerFlags,
  processTryonQueue,
  shouldContinueLoop,
} from "./tryon-worker-lib.mjs"

export async function resolveConsentFromPb(pb, { scope, travelerId }) {
  try {
    const rows = await pb.collection("likeness_consents").getFullList({
      filter: `traveler = "${travelerId}" && scope = "${scope}"`,
    })
    if (Array.isArray(rows) && rows.length > 0) {
      const revoked = rows.some((r) => Boolean(r.revoked_on || r.revoked_at))
      if (revoked) return { consented: false, reason: "likeness consent revoked" }
      const active = rows.some((r) => r.consented !== false && r.granted !== false)
      if (active) return { consented: true }
    }
  } catch {
    // Collection optional on older instances; fall back to travelers.likeness_consent.
  }

  try {
    const trav = await pb.collection("travelers").getOne(travelerId)
    if (trav && trav.likeness_consent === true) {
      return { consented: true }
    }
  } catch {
    return { consented: false, reason: "traveler record unreadable" }
  }
  return { consented: false, reason: "likeness consent missing" }
}

export async function runPass(flags, got, pb, opts = {}) {
  const ensureFn = opts.ensureComfy || runEnsure
  const stopFn = opts.stopComfy || runStopWhenIdle
  const now = new Date()
  const allRows = await pb.collection("artworks").getFullList({
    filter: claimableFilter(now),
  })
  const rows = allRows.filter(isTryonRow)
  const comfy = usesComfyProvider(got.id)
  try {
    if (comfy) await ensureFn({ hasWork: rows.length > 0 })
    const result = await processTryonQueue({
      rows,
      provider: { id: got.id, generate: got.generate },
      now,
      maxTryons: flags.maxTryons,
      leaseMinutes: flags.leaseMinutes,
      checkConsent: (q) => resolveConsentFromPb(pb, q),
      updateRow: async (id, patch) => {
        await pb.collection("artworks").update(id, patch)
      },
      getRow: async (id) => pb.collection("artworks").getOne(id),
      attachFile: async (id, bytes, fields) => {
        await attachArtworkFile(pb, id, bytes, fields)
      },
    })
    logQueueResult(result, got.id)
    return result
  } finally {
    if (comfy) await stopFn()
  }
}

export function startTryonWorker(argv, seams = {}) {
  return runWorkerMain({
    argv,
    label: "tryon-worker",
    parseFlags: parseTryonWorkerFlags,
    getProvider,
    shouldContinueLoop,
    runPass,
    connect: connectAdminOrWorker,
    ...seams,
  })
}

export function runTryonCli() {
  return startTryonWorker(process.argv.slice(2))
}

runCli(import.meta.url, runTryonCli)
