/**
 * Caption worker. Runs on dad2023 (Brief 09).
 * Holds no writer voice. The prompt is already on the row, restamped
 * from a live day snapshot when facts_hash moved.
 *
 *   node host/tools/caption-worker.mjs --max-captions 1
 *   node host/tools/caption-worker.mjs --hold --provider fake
 * Default --interval-seconds 0 is one pass, then exit.
 *
 * --hold is caption-only. Do not copy artwork parseWorkerFlags.
 */
import {
  captionLib as defaultLib,
  voicePack as defaultVoice,
  catalog as defaultCatalog,
} from "./caption-hooks.mjs"
import {
  canLease,
  claimableFilter,
  leaseExpiry as assetLeaseExpiry,
  parseParamsJson,
  pickRequested as leasePickRequested,
  reclaimExpired,
  runQueue,
  shouldContinueLoop,
  storedStatus,
} from "./asset-lease-lib.mjs"

/**
 * The claim protocol is not caption's to hold either. These were byte-for-byte
 * copies of the artwork twin's; the engine in `asset-lease-lib.mjs` now holds
 * one of each. `leaseExpiry` is the single exception and is an ADAPTER below,
 * not a copy: only the fallback minute count differs.
 */
export {
  canLease,
  claimableFilter,
  parseParamsJson,
  reclaimExpired,
  shouldContinueLoop,
}

/**
 * `approved` joins the shared terminal set here: an approved caption is a
 * decision the worker must not overwrite, whereas the artwork worker itself
 * writes `approved` at the end of a successful render.
 */
const TERMINAL = {
  rejected: true,
  failed: true,
  superseded: true,
  published: true,
  approved: true,
}

export function parseCaptionWorkerFlags(argv) {
  const flags = {
    maxCaptions: 1,
    providerId: "ollama-local",
    leaseMinutes: 10,
    intervalSeconds: 0,
    hold: false,
  }
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--max-captions") flags.maxCaptions = Number(args[++i])
    else if (args[i] === "--provider") flags.providerId = args[++i]
    else if (args[i] === "--lease-minutes") flags.leaseMinutes = Number(args[++i])
    else if (args[i] === "--interval-seconds") {
      flags.intervalSeconds = Number(args[++i])
    } else if (args[i] === "--hold") flags.hold = true
  }
  if (!Number.isFinite(flags.maxCaptions) || flags.maxCaptions < 1) {
    flags.maxCaptions = 1
  }
  if (!Number.isFinite(flags.leaseMinutes) || flags.leaseMinutes < 1) {
    flags.leaseMinutes = 10
  }
  if (!Number.isFinite(flags.intervalSeconds) || flags.intervalSeconds < 0) {
    flags.intervalSeconds = 0
  }
  return flags
}

/**
 * The caption queue, oldest request first.
 *
 * An ADAPTER over the one queue order in `asset-lease-lib.mjs`. The only thing
 * that is caption-specific is the eligibility filter (Brief 09 K25: skip
 * `prompt_source=override` rows and rows that already carry text), so that is
 * all this passes. The ORDER is not caption-specific and is no longer held
 * here -- holding it twice is what produced C46.
 */
export function pickRequested(rows, maxCaptions) {
  return leasePickRequested(
    rows,
    maxCaptions,
    (r) => r.prompt_source !== "override" && !r.text
  )
}

/**
 * The caption lease window.
 *
 * An ADAPTER over `asset-lease-lib.leaseExpiry`, which takes the fallback as
 * its third argument. Brief 09 sets the caption worker's `--lease-minutes`
 * default to 10 against artwork's 20; that number is the whole divergence, and
 * holding a second copy of the arithmetic to express it is what the DIVERGENT
 * allowlist was hiding.
 */
export function leaseExpiry(now, leaseMinutes) {
  return assetLeaseExpiry(now, leaseMinutes, 10)
}

export function classifyProviderResult(result) {
  if (!result) return { ok: false, error: "empty body" }
  if (result.error) return { ok: false, error: String(result.error) }
  const text = result.text == null ? "" : String(result.text).trim()
  if (!text) return { ok: false, error: "empty body" }
  return { ok: true, text }
}

export function snapshotFromDay(day, occasions, siblingDays, tripStart, captionLib) {
  const lib = captionLib || defaultLib
  const context = lib.deriveContext({
    row: day || {},
    tripStart: tripStart || "",
    siblingDays: siblingDays || [],
    occasions: occasions || [],
  })
  return { facts_hash: context.facts_hash, context, day: day || {} }
}

function daysSpec(catalog) {
  return (catalog && catalog.CAPTION_OF && catalog.CAPTION_OF.days) || {
    roles: ["hero"],
    subjectKey: ["date"],
  }
}

async function failRow(updateRow, row, error, log, getRow, extra) {
  const status = await storedStatus(getRow, row)
  if (TERMINAL[status] && status !== "approved") {
    log.push({
      id: row.id,
      subject_key: row.subject_key,
      result: "skipped",
      error: "already " + status,
      seconds: 0,
    })
    return
  }
  await updateRow(row.id, {
    status: "failed",
    error,
    lease_expires: "",
    lease_token: "",
    ...(extra || {}),
  })
  log.push({
    id: row.id,
    subject_key: row.subject_key,
    result: "failed",
    error,
    seconds: 0,
  })
}

async function restampFromSnapshot({
  row,
  snapshot,
  ledger,
  updateRow,
  captionLib,
  voice,
  catalog,
}) {
  const lib = captionLib
  const filled = lib.fillCaptionCreate(
    {
      subject_collection: "days",
      subject_id: snapshot.day && snapshot.day.id,
      role: row.role,
      date: snapshot.day && snapshot.day.date,
      kind: snapshot.day && snapshot.day.kind,
      place_name: snapshot.day && snapshot.day.place_name,
      country: snapshot.day && snapshot.day.country,
      currency: snapshot.day && snapshot.day.currency,
      segment_time_offset_min: snapshot.day && snapshot.day.segment_time_offset_min,
      attempt: row.attempt,
    },
    daysSpec(catalog),
    voice,
    snapshot.context,
    ledger
  )
  if (!filled.ok) return { ok: false, error: filled.errors.join(", ") }
  const patch = {
    facts_json: JSON.stringify(snapshot.context),
    facts_hash: filled.facts_hash || snapshot.facts_hash,
    prompt: filled.prompt,
    prompt_hash: filled.prompt_hash,
    prompt_source: filled.prompt_source,
    prompt_version: filled.prompt_version,
    voice_version: filled.voice_version,
    seed: filled.seed,
    params_json: filled.params_json,
  }
  await updateRow(row.id, patch)
  Object.assign(row, patch)
  return { ok: true }
}

/**
 * generateLoop from the design brief. Do not nest provider-fail inside uniqueness.
 */
export async function generateLoop(opts) {
  const o = opts || {}
  const row = o.row
  const provider = o.provider
  const updateRow = o.updateRow
  const getRow = o.getRow
  const loadSnapshot = o.loadSnapshot
  const loadLedger = o.loadLedger
  const log = o.log || []
  const lib = o.captionLib || defaultLib
  const voice = o.voice || defaultVoice
  const catalog = o.catalog || defaultCatalog
  const hold = !!o.hold
  const started = o.started || Date.now()

  if (!row || !provider || typeof provider.generate !== "function") {
    return { ok: false, error: "generateLoop missing provider" }
  }

  while (true) {
    const current = typeof getRow === "function" ? await getRow(row.id) : row
    if (!current || current.status !== "generating") {
      log.push({ id: row.id, result: "skipped" })
      return { ok: true, result: "skipped" }
    }
    Object.assign(row, current)
    const attempt = Number(row.attempt)
    const attemptN = Number.isFinite(attempt) && attempt >= 1 ? attempt : 1
    row.attempt = attemptN
    if (attemptN > 5) {
      await failRow(
        updateRow,
        row,
        "uniqueness exhausted",
        log,
        getRow,
        { attempt: attemptN }
      )
      return { ok: true, result: "failed" }
    }

    const snapshot =
      typeof loadSnapshot === "function"
        ? await loadSnapshot(row)
        : { facts_hash: row.facts_hash, context: {}, day: {} }
    const ledger = typeof loadLedger === "function" ? await loadLedger(row) : []
    if (snapshot && snapshot.facts_hash && snapshot.facts_hash !== row.facts_hash) {
      const stamped = await restampFromSnapshot({
        row,
        snapshot,
        ledger,
        updateRow,
        captionLib: lib,
        voice,
        catalog,
      })
      if (!stamped.ok) {
        await failRow(updateRow, row, stamped.error, log, getRow)
        return { ok: true, result: "failed" }
      }
    }

    const params = parseParamsJson(row)
    let rawText = ""
    let modelId = provider.id || "fake"
    let resultParams = params
    try {
      const result = await provider.generate({
        prompt: row.prompt,
        seed: row.seed,
        max_tokens: params.max_tokens || 24,
        stop: params.stop || ["\n"],
        params,
      })
      const check = classifyProviderResult(result)
      if (!check.ok) {
        throw new Error(check.error)
      }
      rawText = check.text
      if (result.model_id) modelId = result.model_id
      if (result.params) resultParams = result.params
    } catch (err) {
      const msg = String(err && err.message ? err.message : err)
      const fails = (Number(row.provider_fails) || 0) + 1
      row.provider_fails = fails
      if (fails >= 3) {
        await failRow(updateRow, row, msg, log, getRow, {
          provider_fails: fails,
          seed: row.seed,
        })
        return { ok: true, result: "failed" }
      }
      await updateRow(row.id, {
        provider_fails: fails,
        error: msg,
        seed: row.seed,
      })
      continue
    }

    const gated = lib.uniquenessCheck(
      rawText,
      ledger,
      {
        voice,
        placeTokens: (snapshot && snapshot.context && snapshot.context.place_tokens) || [],
      },
      row.subject_key
    )
    if (!gated.ok) {
      const nextAttempt = attemptN + 1
      const nextSeed = lib.seedFor(
        row.subject_key,
        row.role,
        row.prompt_hash,
        nextAttempt
      )
      await updateRow(row.id, {
        attempt: nextAttempt,
        seed: nextSeed,
        error: gated.reasons.join(", "),
        uniqueness_score: gated.uniqueness_score,
        text_raw: rawText,
      })
      row.attempt = nextAttempt
      row.seed = nextSeed
      continue
    }

    const again =
      typeof loadSnapshot === "function"
        ? await loadSnapshot(row)
        : snapshot
    if (again && again.facts_hash && again.facts_hash !== row.facts_hash) {
      const stamped = await restampFromSnapshot({
        row,
        snapshot: again,
        ledger,
        updateRow,
        captionLib: lib,
        voice,
        catalog,
      })
      if (!stamped.ok) {
        await failRow(updateRow, row, stamped.error, log, getRow)
        return { ok: true, result: "failed" }
      }
      continue
    }

    const status = hold ? "review" : "approved"
    const textHash = lib.sha256Hex(gated.text)
    await updateRow(row.id, {
      status,
      text: gated.text,
      text_raw: rawText,
      text_hash: textHash,
      ngrams_json: JSON.stringify(lib.wordNgrams(gated.text, 3)),
      uniqueness_score: gated.uniqueness_score,
      provider_id: provider.id || "fake",
      model_id: modelId,
      params_json: JSON.stringify(resultParams),
      error: "",
      lease_expires: "",
      lease_token: "",
    })
    if (status === "approved" && typeof o.supersedeOlder === "function") {
      await o.supersedeOlder(row)
    }
    log.push({
      id: row.id,
      subject_key: row.subject_key,
      result: status,
      seconds: Math.round((Date.now() - started) / 1000),
    })
    return { ok: true, result: status }
  }
}

export async function processQueue({
  rows,
  provider,
  now,
  maxCaptions,
  leaseMinutes,
  updateRow,
  getRow,
  loadSnapshot,
  loadLedger,
  hold,
  captionLib,
  voice,
  catalog,
  supersedeOlder,
}) {
  return runQueue({
    rows,
    now,
    max: maxCaptions,
    leaseMinutes: leaseMinutes || 10,
    updateRow,
    getRow,
    eligible: (r) => r.prompt_source !== "override" && !r.text,
    leaseExtra: (row, current) => ({
      seed: current && current.seed != null ? current.seed : row.seed,
    }),
    processRow: async (row, ctx) => {
      if (ctx.leased) {
        Object.assign(row, ctx.leased)
      } else {
        row.status = "generating"
        row.lease_expires = ctx.lease
        row.lease_token = ctx.token
      }
      await generateLoop({
        row,
        provider,
        now: ctx.now,
        updateRow,
        getRow,
        loadSnapshot,
        loadLedger,
        hold,
        captionLib,
        voice,
        catalog,
        supersedeOlder,
        log: ctx.log,
        started: ctx.started,
      })
      return { processed: 1 }
    },
  })
}
