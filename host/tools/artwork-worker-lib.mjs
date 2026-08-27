/**
 * Artwork worker. Runs on dad2023 (Brief 08 K12).
 * Holds no prompt logic. The prompt is already on the row.
 *
 *   node host/tools/artwork-worker.mjs --max-images 1
 *   node host/tools/artwork-worker.mjs --interval-seconds 30
 * Default --interval-seconds 0 is one pass, then exit.
 */
import { promptLib, roleRecipe } from "./artwork-hooks.mjs"
import {
  TERMINAL,
  canLease,
  claimableFilter,
  failRow,
  leaseExpiry,
  parseParamsJson,
  pickRequested as leasePickRequested,
  reclaimExpired,
  runQueue,
  shouldContinueLoop,
  storedStatus,
} from "./asset-lease-lib.mjs"

/**
 * The claim protocol is not artwork's to hold. Every one of these was a
 * byte-for-byte copy of the caption twin's until the engine in
 * `asset-lease-lib.mjs` was actually wired in; Phase 2.4 wrote that engine and
 * left both workers running their own copies, which is the same "authored but
 * nothing imported it" shape that let defect C46 survive its own fix.
 *
 * `leaseExpiry` is re-exported rather than adapted because artwork's fallback
 * IS the shared default of 20 minutes. The caption twin adapts it to 10.
 */
export {
  canLease,
  claimableFilter,
  leaseExpiry,
  parseParamsJson,
  reclaimExpired,
  shouldContinueLoop,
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

/** Fail this row and bump its attempt, through the shared terminal-status gate. */
function failArtworkRow({ updateRow, row, error, log, getRow }) {
  return failRow({
    updateRow,
    row,
    error,
    log,
    getRow,
    patch: { attempt: (row.attempt || 1) + 1 },
  })
}

/**
 * The artwork worker pass.
 *
 * An ADAPTER over `runQueue` in `asset-lease-lib.mjs`, not a second copy of the
 * claim protocol. Reclaiming expired leases, skipping held ones, re-reading the
 * row before leasing, writing a random token and verifying it won the race are
 * identical on both workers and now live once. What is artwork's alone is here:
 * the render size preflight, the seed stamp that must land on the generating
 * write, and the single-shot render-then-attachFile body (Brief 08).
 */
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
  return runQueue({
    rows,
    now,
    max: maxImages,
    leaseMinutes,
    updateRow,
    getRow,
    preflight: (row) => {
      let expected
      try {
        expected = renderSizeFor(row.role)
      } catch (err) {
        return {
          ok: false,
          error: String(err && err.message ? err.message : err),
          patch: { attempt: (row.attempt || 1) + 1 },
        }
      }
      if (row.seed == null || row.seed === "") {
        row.seed = promptLib.seedFor(
          row.subject_key,
          row.role,
          row.prompt_hash,
          row.attempt == null || row.attempt === "" ? 1 : row.attempt
        )
      }
      return { ok: true, expected }
    },
    leaseExtra: (row) => ({ seed: row.seed }),
    processRow: async (row, ctx) => {
      const log = ctx.log
      const expected = ctx.pre.expected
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
          await failArtworkRow({ updateRow, row, error: check.error, log, getRow })
          return { processed: 1 }
        }
        if (typeof attachFile !== "function") {
          await failArtworkRow({
            updateRow,
            row,
            error: "attachFile required",
            log,
            getRow,
          })
          return { processed: 1 }
        }
        const attachStatus = await storedStatus(getRow, row)
        if (TERMINAL[attachStatus]) {
          log.push({
            id: row.id,
            result: "skipped",
            error: "already " + attachStatus,
          })
          return { processed: 0 }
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
          seconds: Math.round((Date.now() - ctx.started) / 1000),
        })
        return { processed: 1 }
      } catch (err) {
        await failArtworkRow({
          updateRow,
          row,
          error: String(err && err.message ? err.message : err),
          log,
          getRow,
        })
        return { processed: 1 }
      }
    },
  })
}
