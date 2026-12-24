/**
 * In-town reason worker.
 *   node host/tools/intown-worker.mjs --max-options 1
 *   node host/tools/intown-worker.mjs --provider fake
 *   node host/tools/intown-worker.mjs --hold
 * Default provider is spacexai. One pass, then exit.
 * --interval-seconds N>0 loops. --hold keeps every reason off the row.
 */
import { getProvider } from "./intown-providers/index.mjs"
import {
  eligibleOptionRows,
  hydrateOptionTravelerTags,
  needsInterestHydration,
  parseIntownWorkerFlags,
  processQueue,
  readReasonRule,
  shouldContinueLoop,
} from "./intown-worker-lib.mjs"
import {
  connectAdminOrWorker,
  logQueueResult,
  runCli,
  runWorkerMain,
} from "./artwork-cli-bootstrap.mjs"

export async function runPass(flags, got, pb, opts = {}) {
  const allRows = await pb.collection("intown_options").getFullList()
  let rows = eligibleOptionRows(allRows, Boolean(flags && flags.force))
  if (needsInterestHydration(rows)) {
    let interests = []
    try {
      interests = await pb.collection("intown_interests").getFullList()
    } catch {
      interests = []
    }
    rows = hydrateOptionTravelerTags(rows, interests)
  }
  const rule = opts.rule || readReasonRule(opts.packPath)
  const result = await processQueue({
    rows,
    provider: { id: got.id, generate: got.generate },
    maxOptions: flags.maxOptions,
    hold: flags.hold,
    force: Boolean(flags && flags.force),
    rule,
    updateRow: async (id, patch) => {
      await pb.collection("intown_options").update(id, patch)
    },
  })
  logQueueResult(result, got.id)
  return result
}

export function startIntownWorker(argv, seams) {
  return runWorkerMain({
    argv,
    label: "intown-worker",
    parseFlags: parseIntownWorkerFlags,
    getProvider,
    shouldContinueLoop,
    runPass,
    connect: connectAdminOrWorker,
    ...(seams || {}),
  })
}

export function runIntownCli() {
  return startIntownWorker(process.argv.slice(2))
}

runCli(import.meta.url, runIntownCli)
