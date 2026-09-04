/**
 * Walk worker. Holds no question logic: the prompt is already on the row.
 *
 *   node host/tools/walk-worker.mjs --max-walks 9
 *   node host/tools/walk-worker.mjs --max-walks 1 --provider fake
 * Default --provider geodesic, the deterministic derivation.
 * Default --interval-seconds 0 is one pass, then exit.
 *
 * There is no scheduled task for this worker and no register-walk-worker.ps1.
 * Nine rows, once, run by hand - a recurring trigger for that is machinery
 * nobody would ever look at again.
 *
 * WHAT IS SHARED, AND WHAT IS NOT
 * -------------------------------
 * The claim protocol is not walk's to hold. Reclaiming expired leases, skipping
 * held ones, re-reading the row before leasing, writing a random token and
 * verifying it won the race are identical on every asset worker and live once,
 * in asset-lease-lib.mjs. Two copies of a state machine drift silently - that
 * is the shape that let `captions` miss the autodate fields `artworks` got.
 *
 * `pickRequested` and `leaseExpiry` are NOT re-exported here, deliberately.
 * Walk needs neither an eligibility filter nor a different lease window, so it
 * has nothing to adapt; re-exporting them would put two more names into the
 * twin-parity intersection for no reason, and a DIVERGENT citation is a claim
 * that two sides genuinely differ. Walk's queue order and lease window are the
 * shared ones, unchanged, and `host/tests/walk/worker_lease.test.js` drives them
 * from host/tools/asset-lease-lib.mjs directly.
 *
 * What IS walk's alone is the asset physics: one provider call, then
 * `walk_lib.minutesPresent` deciding whether the answer is one a reviewer can
 * act on. Nothing is rounded and nothing is clamped, because the client refuses
 * a fractional or negative duration outright and a quietly rounded number would
 * be one nobody chose.
 */
import { walkLib, catalog, methodFor } from "./walk-hooks.mjs"
import {
  canLease,
  claimableFilter,
  failRow,
  parseParamsJson,
  reclaimExpired,
  runQueue,
  shouldContinueLoop,
  storedStatus,
} from "./asset-lease-lib.mjs"

export { canLease, claimableFilter, parseParamsJson, reclaimExpired, shouldContinueLoop }

const SPEC = catalog.WALK_OF.days

/**
 * `approved` joins the shared terminal set: this worker writes `review` and
 * never `approved`, so an approved walk is always a person's decision, and a
 * worker that overwrote one would silently replace a reviewed number.
 */
export const TERMINAL = {
  rejected: true,
  failed: true,
  superseded: true,
  published: true,
  approved: true,
}

export function parseWalkWorkerFlags(argv) {
  const flags = {
    maxWalks: 1,
    // The SOURCE OF TRUTH, not the fake and not the retired model. A bare run
    // used to default to ollama-local, so a re-request answered by
    // `node host/tools/walk-worker.mjs --max-walks 9` filled all nine rows with
    // seed-dependent LLM minutes - the 2.7x swing the geodesic method exists
    // to retire - while walk-providers/index.mjs claimed nothing selects
    // ollama-local unless a person types it. Now nothing does.
    providerId: "geodesic",
    leaseMinutes: 20,
    intervalSeconds: 0,
  }
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--max-walks") flags.maxWalks = Number(args[++i])
    else if (args[i] === "--provider") flags.providerId = args[++i]
    else if (args[i] === "--lease-minutes") flags.leaseMinutes = Number(args[++i])
    else if (args[i] === "--interval-seconds") {
      flags.intervalSeconds = Number(args[++i])
    }
  }
  if (!Number.isFinite(flags.maxWalks) || flags.maxWalks < 1) flags.maxWalks = 1
  if (!Number.isFinite(flags.leaseMinutes) || flags.leaseMinutes < 1) {
    flags.leaseMinutes = 20
  }
  if (!Number.isFinite(flags.intervalSeconds) || flags.intervalSeconds < 0) {
    flags.intervalSeconds = 0
  }
  return flags
}

/**
 * Is this provider answer one a reviewer can act on?
 *
 * The plausibility rules are not restated here: `walk_lib.minutesPresent` holds
 * them, and it is the same function the review CLI's approval gate calls. One
 * definition of "usable minutes", read at both ends of the pipeline.
 */
export function classifyWalkAnswer(result, method) {
  if (!result) return { ok: false, error: "empty body" }
  if (result.error) return { ok: false, error: String(result.error) }
  const check = walkLib.minutesPresent(
    {
      walk_min: result.walk_min,
      taxi_min: result.taxi_min,
      basis: result.basis == null ? "" : String(result.basis),
    },
    method
  )
  if (!check.ok) return { ok: false, error: (check.errors || []).join(", ") }
  return {
    ok: true,
    walk_min: result.walk_min,
    taxi_min: result.taxi_min,
    basis: String(result.basis),
  }
}

function failWalkRow({ updateRow, row, error, log, getRow }) {
  return failRow({
    updateRow,
    row,
    error,
    log,
    getRow,
    terminal: TERMINAL,
    patch: { attempt: (row.attempt || 1) + 1 },
  })
}

/**
 * The per-asset body: ask once, check the answer, write it for review.
 *
 * One attempt, not a loop. A caption regenerates because uniqueness is a
 * property of the whole ledger (Brief 09 K26); a walk answer is right or wrong
 * on its own, so a second roll of the same question at the same seed is not a
 * better answer, it is the same one.
 */
export async function processRow({
  row,
  provider,
  method,
  updateRow,
  getRow,
  log,
  started,
}) {
  let result
  try {
    result = await provider.generate({
      prompt: row.prompt,
      seed: row.seed,
      // The port identity, as DATA rather than as prose to be parsed back out
      // of row.prompt. A deterministic provider needs to know which port this
      // row is about; the prompt is a question written for a language model,
      // and a provider that read the place out of that sentence would depend
      // on its wording. `place_name` and `country` are columns on the row
      // (015_walks.js), stamped at request time by fillWalkCreate, so the
      // provider contract does not widen - the params bag it already receives
      // carries two more keys. The columns win over anything params_json holds:
      // the column is the record of which port was asked.
      params: {
        ...parseParamsJson(row),
        place_name: row.place_name,
        country: row.country,
      },
    })
  } catch (err) {
    await failWalkRow({
      updateRow,
      row,
      error: String(err && err.message ? err.message : err),
      log,
      getRow,
    })
    return { processed: 1 }
  }
  const check = classifyWalkAnswer(result, method)
  if (!check.ok) {
    await failWalkRow({ updateRow, row, error: check.error, log, getRow })
    return { processed: 1 }
  }
  // The status as STORED, not as remembered: while the provider was thinking,
  // a person may have rejected this row or approved a rival.
  const status = await storedStatus(getRow, row)
  if (TERMINAL[status]) {
    log.push({
      id: row.id,
      subject_key: row.subject_key,
      result: "skipped",
      error: "already " + status,
      seconds: 0,
    })
    return { processed: 0 }
  }
  await updateRow(row.id, {
    status: "review",
    walk_min: check.walk_min,
    taxi_min: check.taxi_min,
    basis: check.basis,
    provider_id: provider.id || "fake",
    model_id: result.model_id || provider.id || "fake",
    params_json: JSON.stringify(result.params || {}),
    seed: row.seed,
    error: "",
    lease_expires: "",
    lease_token: "",
  })
  log.push({
    id: row.id,
    subject_key: row.subject_key,
    result: "review",
    seconds: Math.round((Date.now() - started) / 1000),
  })
  return { processed: 1 }
}

/**
 * The walk worker pass.
 *
 * An ADAPTER over `runQueue`, not a second copy of the claim protocol. What it
 * injects is the preflight -- a row with no prompt or no seed cannot be
 * answered reproducibly, and failing it before the lease write keeps a
 * hopeless row out of the generating state -- and the single-shot body above.
 */
export async function processQueue({
  rows,
  provider,
  now,
  maxWalks,
  leaseMinutes,
  updateRow,
  getRow,
  method,
}) {
  const m = method || methodFor(SPEC)
  return runQueue({
    rows,
    now,
    max: maxWalks,
    leaseMinutes,
    updateRow,
    getRow,
    preflight: (row) => {
      const bump = { attempt: (row.attempt || 1) + 1 }
      if (!row.prompt || String(row.prompt).trim() === "") {
        return { ok: false, error: "row has no prompt", patch: bump }
      }
      // Never invented here. The seed is stamped at request time from the
      // subject key, role, prompt hash and attempt, so a re-request reproduces
      // its own row; a worker that made one up would break that.
      if (row.seed == null || row.seed === "") {
        return { ok: false, error: "row has no seed", patch: bump }
      }
      return { ok: true }
    },
    processRow: (row, ctx) =>
      processRow({
        row,
        provider,
        method: m,
        updateRow,
        getRow,
        log: ctx.log,
        started: ctx.started,
      }),
  })
}
