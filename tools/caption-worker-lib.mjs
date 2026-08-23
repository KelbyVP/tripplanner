/**
 * Caption worker. Runs on dad2023 (Brief 09).
 * Holds no writer voice. The prompt is already on the row, restamped
 * from a live day snapshot when facts_hash moved.
 *
 *   node tools/caption-worker.mjs --max-captions 1
 *   node tools/caption-worker.mjs --hold --provider fake
 * Default --interval-seconds 0 is one pass, then exit.
 *
 * --hold is caption-only. Do not copy artwork parseWorkerFlags.
 */
import crypto from "node:crypto"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { pickRequested as leasePickRequested } from "./asset-lease-lib.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const defaultLib = require(join(root, "pb", "pb_hooks", "caption_lib.js"))
const defaultVoice = require(join(root, "pb", "pb_hooks", "caption_voice_pack.js"))
const defaultCatalog = require(join(root, "pb", "pb_hooks", "catalog.js"))

const TERMINAL = {
  rejected: true,
  failed: true,
  superseded: true,
  published: true,
  approved: true,
}

function newLeaseToken() {
  return crypto.randomBytes(16).toString("hex")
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

export function shouldContinueLoop(opts) {
  const o = opts || {}
  if (o.stop) return false
  const n = Number(o.intervalSeconds)
  if (!Number.isFinite(n) || n <= 0) return false
  return true
}

export function reclaimExpired(rows, now) {
  const t = now instanceof Date ? now : new Date(now)
  const out = []
  for (const row of rows || []) {
    if (row.status !== "generating") continue
    if (!row.lease_expires) continue
    if (new Date(row.lease_expires) < t) out.push(row)
  }
  return out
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

export function leaseExpiry(now, leaseMinutes) {
  const t = now instanceof Date ? new Date(now.getTime()) : new Date(now)
  t.setUTCMinutes(t.getUTCMinutes() + (leaseMinutes || 10))
  return t.toISOString()
}

export function canLease(row, now) {
  if (!row) return false
  if (row.status === "requested") return true
  const t = now instanceof Date ? now : new Date(now)
  return (
    row.status === "generating" &&
    Boolean(row.lease_expires) &&
    new Date(row.lease_expires) < t
  )
}

export function claimableFilter(now) {
  const t = now instanceof Date ? now : new Date(now)
  return (
    'status = "requested" || (status = "generating" && lease_expires < "' +
    t.toISOString() +
    '")'
  )
}

export function parseParamsJson(row) {
  const raw = row && row.params_json
  if (raw == null || raw === "") return {}
  if (typeof raw === "object" && !Array.isArray(raw)) return raw
  try {
    const parsed = JSON.parse(String(raw))
    if (parsed && typeof parsed === "object" && !Array.isArray(parsed)) return parsed
    return {}
  } catch (err) {
    return {}
  }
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

async function storedStatus(getRow, row) {
  if (typeof getRow === "function") {
    const cur = await getRow(row.id)
    return cur && cur.status
  }
  return row && row.status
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
      port_name: snapshot.day && snapshot.day.port_name,
      country: snapshot.day && snapshot.day.country,
      currency: snapshot.day && snapshot.day.currency,
      ship_time_offset_min: snapshot.day && snapshot.day.ship_time_offset_min,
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
  const t = now || new Date()
  const log = []
  for (const expired of reclaimExpired(rows, t)) {
    await updateRow(expired.id, {
      status: "requested",
      attempt: (expired.attempt || 1) + 1,
      lease_expires: "",
      lease_token: "",
      error: "lease expired",
    })
    expired.status = "requested"
    expired.attempt = (expired.attempt || 1) + 1
    log.push({ id: expired.id, result: "reclaimed" })
  }
  const held = (rows || []).filter((r) => {
    return (
      r.status === "generating" &&
      r.lease_expires &&
      new Date(r.lease_expires) >= t
    )
  })
  for (const h of held) {
    log.push({ id: h.id, result: "skipped" })
  }
  const batch = pickRequested(rows, maxCaptions)
  if (batch.length < 1 && held.length < 1 && log.every((l) => l.result !== "reclaimed")) {
    return { ok: true, processed: 0, log }
  }
  let processed = 0
  for (const row of batch) {
    const started = Date.now()
    const current = typeof getRow === "function" ? await getRow(row.id) : row
    if (!canLease(current, t)) {
      log.push({ id: row.id, result: "skipped" })
      continue
    }
    const lease = leaseExpiry(t, leaseMinutes)
    const token = newLeaseToken()
    await updateRow(row.id, {
      status: "generating",
      lease_expires: lease,
      lease_token: token,
      seed: current.seed != null ? current.seed : row.seed,
    })
    if (typeof getRow === "function") {
      const heldRow = await getRow(row.id)
      if (
        !heldRow ||
        heldRow.status !== "generating" ||
        String(heldRow.lease_token || "") !== token
      ) {
        log.push({ id: row.id, result: "skipped" })
        continue
      }
      Object.assign(row, heldRow)
    } else {
      row.status = "generating"
      row.lease_expires = lease
      row.lease_token = token
    }
    await generateLoop({
      row,
      provider,
      now: t,
      updateRow,
      getRow,
      loadSnapshot,
      loadLedger,
      hold,
      captionLib,
      voice,
      catalog,
      supersedeOlder,
      log,
      started,
    })
    processed += 1
  }
  return { ok: true, processed, log }
}
