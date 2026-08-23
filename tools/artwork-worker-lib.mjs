/**
 * Artwork worker. Runs on dad2023 (Brief 08 K12).
 * Holds no prompt logic. The prompt is already on the row.
 *
 *   node tools/artwork-worker.mjs --max-images 1
 *   node tools/artwork-worker.mjs --interval-seconds 30
 * Default --interval-seconds 0 is one pass, then exit.
 */
import crypto from "node:crypto"
import { promptLib, roleRecipe } from "./artwork-hooks.mjs"
import { pickRequested as leasePickRequested } from "./asset-lease-lib.mjs"

export function sha256Bytes(buf) {
  return promptLib.sha256Bytes(buf)
}

export function renderSizeFor(role) {
  const recipe = roleRecipe(role)
  return { width: recipe.render[0], height: recipe.render[1] }
}

export function hashBytes(buf) {
  return sha256Bytes(buf)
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
 * The artwork queue, oldest request first.
 *
 * This is an ADAPTER over the one queue order in `asset-lease-lib.mjs`, not a
 * second copy of it: artwork has no extra eligibility filter, so it passes
 * none, while the caption twin passes Brief 09 K25's. Holding the comparator
 * here as well is what produced C46 -- the tiebreak had to be fixed in four
 * places and was fixed in none.
 */
export function pickRequested(rows, maxImages) {
  return leasePickRequested(rows, maxImages)
}

export function parseWorkerFlags(argv) {
  const flags = {
    maxImages: 1,
    providerId: "sdxl-comfyui",
    leaseMinutes: 20,
    intervalSeconds: 0,
  }
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--max-images") flags.maxImages = Number(args[++i])
    else if (args[i] === "--provider") flags.providerId = args[++i]
    else if (args[i] === "--lease-minutes") flags.leaseMinutes = Number(args[++i])
    else if (args[i] === "--interval-seconds") {
      flags.intervalSeconds = Number(args[++i])
    }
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

export function artworkImageFile(bytes, name) {
  const buf = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes || [])
  const fileName = name || "image.png"
  if (typeof File === "function") {
    return new File([buf], fileName, { type: "image/png" })
  }
  const blob = new Blob([buf], { type: "image/png" })
  blob.name = fileName
  return blob
}

export async function attachArtworkFile(pb, id, bytes, fields) {
  const file = artworkImageFile(bytes, "image.png")
  return pb.collection("artworks").update(id, { ...(fields || {}), image: file })
}

export function leaseExpiry(now, leaseMinutes) {
  const t = now instanceof Date ? new Date(now.getTime()) : new Date(now)
  t.setUTCMinutes(t.getUTCMinutes() + (leaseMinutes || 20))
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

export function classifyGenerateResult(result, expected) {
  if (!result || !result.bytes || result.bytes.length < 1) {
    return { ok: false, error: "provider returned zero bytes" }
  }
  if (result.width == null || result.height == null) {
    return { ok: false, error: "provider omitted width or height" }
  }
  const w = result.width
  const h = result.height
  if (w !== expected.width || h !== expected.height) {
    return {
      ok: false,
      error:
        "wrong size " +
        w +
        "x" +
        h +
        " expected " +
        expected.width +
        "x" +
        expected.height,
    }
  }
  return { ok: true }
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

export function claimableFilter(now) {
  const t = now instanceof Date ? now : new Date(now)
  return (
    'status = "requested" || (status = "generating" && lease_expires < "' +
    t.toISOString() +
    '")'
  )
}

const TERMINAL = {
  rejected: true,
  failed: true,
  superseded: true,
  published: true,
}

function newLeaseToken() {
  return crypto.randomBytes(16).toString("hex")
}

async function storedStatus(getRow, row) {
  if (typeof getRow === "function") {
    const cur = await getRow(row.id)
    return cur && cur.status
  }
  return row && row.status
}

async function failRow(updateRow, row, error, log, getRow) {
  const status = await storedStatus(getRow, row)
  if (TERMINAL[status]) {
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
    attempt: (row.attempt || 1) + 1,
    lease_expires: "",
    lease_token: "",
  })
  log.push({
    id: row.id,
    subject_key: row.subject_key,
    result: "failed",
    error,
    seconds: 0,
  })
}

export async function processQueue({
  rows,
  provider,
  now,
  maxImages,
  leaseMinutes,
  updateRow,
  attachFile,
  getRow,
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
  // Skip rows whose lease is still held.
  const held = rows.filter((r) => {
    return (
      r.status === "generating" &&
      r.lease_expires &&
      new Date(r.lease_expires) >= t
    )
  })
  for (const h of held) {
    log.push({ id: h.id, result: "skipped" })
  }
  const batch = pickRequested(rows, maxImages)
  if (batch.length < 1 && held.length < 1 && log.every((l) => l.result !== "reclaimed")) {
    return { ok: true, processed: 0, log }
  }
  let processed = 0
  for (const row of batch) {
    const started = Date.now()
    let expected
    try {
      expected = renderSizeFor(row.role)
    } catch (err) {
      await failRow(
        updateRow,
        row,
        String(err && err.message ? err.message : err),
        log,
        getRow
      )
      processed += 1
      continue
    }
    if (row.seed == null || row.seed === "") {
      row.seed = promptLib.seedFor(
        row.subject_key,
        row.role,
        row.prompt_hash,
        row.attempt == null || row.attempt === "" ? 1 : row.attempt
      )
    }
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
      seed: row.seed,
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
    }
    try {
      const result = await provider.generate({
        prompt: row.prompt,
        negative: row.negative,
        seed: row.seed,
        width: expected.width,
        height: expected.height,
        params: parseParamsJson(row),
      })
      const check = classifyGenerateResult(result, expected)
      if (!check.ok) {
        await failRow(updateRow, row, check.error, log, getRow)
        processed += 1
        continue
      }
      if (typeof attachFile !== "function") {
        await failRow(updateRow, row, "attachFile required", log, getRow)
        processed += 1
        continue
      }
      const attachStatus = await storedStatus(getRow, row)
      if (TERMINAL[attachStatus]) {
        log.push({
          id: row.id,
          result: "skipped",
          error: "already " + attachStatus,
        })
        continue
      }
      const sha = sha256Bytes(result.bytes)
      await attachFile(row.id, result.bytes, {
        status: "approved",
        provider_id: provider.id || "fake",
        model_id: result.model_id,
        seed: row.seed,
        params_json: JSON.stringify(result.params || {}),
        image_sha256: sha,
        width: expected.width,
        height: expected.height,
        lease_expires: "",
        lease_token: "",
      })
      log.push({
        id: row.id,
        subject_key: row.subject_key,
        result: "approved",
        seconds: Math.round((Date.now() - started) / 1000),
      })
      processed += 1
    } catch (err) {
      await failRow(
        updateRow,
        row,
        String(err && err.message ? err.message : err),
        log,
        getRow
      )
      processed += 1
    }
  }
  return { ok: true, processed, log }
}
