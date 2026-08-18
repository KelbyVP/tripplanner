/**
 * Artwork worker. Runs on dad2023 (Brief 08 K12).
 * Holds no prompt logic. The prompt is already on the row.
 *
 *   node tools/artwork-worker.mjs --max-images 1
 *   node tools/artwork-worker.mjs --interval-seconds 30
 * Default --interval-seconds 0 is one pass, then exit.
 */
import { promptLib, roleRecipe } from "./artwork-hooks.mjs"
import {
  reclaimExpired,
  canLease,
  claimableFilter,
  shouldContinueLoop,
  parseParamsJson,
  leaseExpiry as sharedLeaseExpiry,
} from "./pipeline/lease.mjs"
import {
  processQueue as sharedProcessQueue,
  pickRequested as sharedPickRequested,
} from "./pipeline/worker.mjs"

export {
  reclaimExpired,
  canLease,
  claimableFilter,
  shouldContinueLoop,
  parseParamsJson,
}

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

export function pickRequested(rows, maxImages) {
  return sharedPickRequested(rows, maxImages)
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
  return sharedLeaseExpiry(now, leaseMinutes, 20)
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

const TERMINAL = {
  rejected: true,
  failed: true,
  superseded: true,
  published: true,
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
  return sharedProcessQueue({
    rows,
    now,
    maxItems: maxImages,
    leaseMinutes,
    fallbackMinutes: 20,
    updateRow,
    getRow,
    pickRequested,
    leaseFields: (row) => ({ seed: row.seed }),
    prepare: async ({ row, log }) => {
      try {
        row._expected = renderSizeFor(row.role)
      } catch (err) {
        await failRow(
          updateRow,
          row,
          String(err && err.message ? err.message : err),
          log,
          getRow
        )
        return { failed: true }
      }
      if (row.seed == null || row.seed === "") {
        row.seed = promptLib.seedFor(
          row.subject_key,
          row.role,
          row.prompt_hash,
          row.attempt == null || row.attempt === "" ? 1 : row.attempt
        )
      }
      return {}
    },
    runJob: async ({ row, log, started }) => {
      const expected = row._expected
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
          return { processed: true }
        }
        if (typeof attachFile !== "function") {
          await failRow(updateRow, row, "attachFile required", log, getRow)
          return { processed: true }
        }
        const attachStatus = await storedStatus(getRow, row)
        if (TERMINAL[attachStatus]) {
          log.push({
            id: row.id,
            result: "skipped",
            error: "already " + attachStatus,
          })
          return { processed: false }
        }
        const sha = sha256Bytes(result.bytes)
        const pins = promptLib.defaultInputPins(row)
        await attachFile(row.id, result.bytes, {
          status: "approved",
          provider_id: provider.id || "fake",
          model_id: result.model_id,
          seed: row.seed,
          params_json: JSON.stringify(result.params || {}),
          image_sha256: sha,
          width: expected.width,
          height: expected.height,
          source_media: pins.source_media,
          input_sha256: pins.input_sha256,
          lease_expires: "",
          lease_token: "",
        })
        log.push({
          id: row.id,
          subject_key: row.subject_key,
          result: "approved",
          seconds: Math.round((Date.now() - started) / 1000),
        })
        return { processed: true }
      } catch (err) {
        await failRow(
          updateRow,
          row,
          String(err && err.message ? err.message : err),
          log,
          getRow
        )
        return { processed: true }
      }
    },
  })
}
