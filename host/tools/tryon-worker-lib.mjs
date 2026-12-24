/**
 * Pre-trip garment try-on queue logic.
 *
 * Verifies active `likeness_consents` and `source_media` / `input_sha256`
 * provenance in `runQueue`'s preflight BEFORE leasing or running ComfyUI.
 */
import { createHash } from "node:crypto"
import {
  TERMINAL,
  claimableFilter,
  failRow,
  parseParamsJson,
  runQueue,
  shouldContinueLoop,
  storedStatus,
} from "./asset-lease-lib.mjs"
import { parseAssetWorkerFlags } from "./lib/args.mjs"

export { claimableFilter, shouldContinueLoop }

export const DEFAULT_TRYON_SIZE = Object.freeze({ width: 768, height: 1024 })
const SHA256_RE = /^[0-9a-f]{64}$/i

export function parseTryonWorkerFlags(argv) {
  return parseAssetWorkerFlags(argv, {
    maxKey: "maxTryons",
    maxFlag: "--max-tryons",
    maxDefault: 1,
    providerId: "sdxl-comfyui",
    leaseDefault: 20,
  })
}

export function isTryonRow(row) {
  if (!row || typeof row !== "object") return false
  if (row.role === "tryon" || row.subject_collection === "travelers") return true
  return Array.isArray(row.source_media) && row.source_media.length > 0
}

export function tryonSizeFor(row) {
  const params = parseParamsJson(row)
  const w = Number(params.width)
  const h = Number(params.height)
  if (Number.isInteger(w) && w > 0 && Number.isInteger(h) && h > 0) {
    return { width: w, height: h }
  }
  return { width: DEFAULT_TRYON_SIZE.width, height: DEFAULT_TRYON_SIZE.height }
}

export async function verifyTryonConsent(row, checkConsent) {
  const travelerId = row && row.subject_id ? String(row.subject_id).trim() : ""
  if (!row || row.subject_collection !== "travelers" || !travelerId) {
    return { ok: false, error: "tryon row must target subject_collection travelers" }
  }
  const media = Array.isArray(row.source_media)
    ? row.source_media.filter(Boolean)
    : row.source_media
    ? [row.source_media]
    : []
  if (media.length < 1) {
    return { ok: false, error: "tryon source_media provenance is required" }
  }
  if (!SHA256_RE.test(String(row.input_sha256 ?? ""))) {
    return { ok: false, error: "tryon input_sha256 must be 64 hex characters" }
  }
  const verdict = await checkConsent({
    scope: String(row.scope ?? ""),
    travelerId,
    row,
  })
  if (!verdict || verdict.consented !== true) {
    return {
      ok: false,
      error: (verdict && verdict.reason) || "likeness consent missing or revoked",
    }
  }
  return { ok: true }
}

function nextAttempt(row) {
  return (Number(row.attempt) || 1) + 1
}

export async function processTryonQueue({
  rows,
  provider,
  now,
  maxTryons,
  leaseMinutes,
  checkConsent,
  updateRow,
  getRow,
  attachFile,
}) {
  const list = Array.isArray(rows) ? rows.filter(isTryonRow) : []
  return runQueue({
    rows: list,
    now,
    max: maxTryons,
    leaseMinutes,
    updateRow,
    getRow,
    preflight: async (row) => {
      const check = await verifyTryonConsent(row, checkConsent)
      if (!check.ok) {
        return { ok: false, error: check.error, patch: { attempt: nextAttempt(row) } }
      }
      if (row.seed == null || row.seed === "") row.seed = 424242
      return { ok: true, size: tryonSizeFor(row) }
    },
    leaseExtra: (row) => ({ seed: row.seed }),
    processRow: async (row, ctx) => {
      const { size } = ctx.pre
      try {
        const result = await provider.generate({
          prompt: row.prompt,
          negative: row.negative,
          seed: row.seed,
          width: size.width,
          height: size.height,
          params: parseParamsJson(row),
        })
        if (!result || !result.bytes || result.bytes.length < 1) {
          await failRow({
            updateRow,
            row,
            error: "provider returned zero bytes",
            log: ctx.log,
            getRow,
            patch: { attempt: nextAttempt(row) },
          })
          return { processed: 1 }
        }
        const statusNow = await storedStatus(getRow, row)
        if (TERMINAL[statusNow]) {
          ctx.log.push({ id: row.id, result: "skipped", error: "already " + statusNow })
          return { processed: 0 }
        }
        const sha = createHash("sha256").update(Uint8Array.from(result.bytes)).digest("hex")
        await attachFile(row.id, result.bytes, {
          status: "review",
          provider_id: provider.id,
          model_id: result.model_id ?? "",
          seed: row.seed,
          params_json: JSON.stringify(result.params ?? {}),
          image_sha256: sha,
          width: size.width,
          height: size.height,
          lease_expires: "",
          lease_token: "",
        })
        ctx.log.push({
          id: row.id,
          subject_key: row.subject_key,
          result: "review",
          seconds: Math.round((Date.now() - ctx.started) / 1000),
        })
        return { processed: 1 }
      } catch (err) {
        await failRow({
          updateRow,
          row,
          error: String(err instanceof Error ? err.message : err),
          log: ctx.log,
          getRow,
          patch: { attempt: nextAttempt(row) },
        })
        return { processed: 1 }
      }
    },
  })
}
