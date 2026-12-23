/**
 * In-town reason worker.
 *
 *   node host/tools/intown-worker.mjs --max-options 1
 *   node host/tools/intown-worker.mjs --provider fake --hold
 *
 * Default provider is spacexai. TP_INTOWN_PROVIDER overrides that default.
 * One pass, then exit. --interval-seconds N>0 loops.
 *
 * The pack owns the prompt and the word cap. A reason is written onto
 * intown_options.reason only when the provider did not hold it and the word
 * count is within that cap. A held line stays off the row.
 */
import { existsSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { shouldContinueLoop } from "./asset-lease-lib.mjs"
import { countWords } from "./intown-providers/words.mjs"
import { parseAssetWorkerFlags } from "./lib/args.mjs"

export { shouldContinueLoop }

export const DEFAULT_MAX_WORDS = 15

export const DEFAULT_PROMPT =
  "Synthesize one reason of at most 15 words for why this option fits the traveler. " +
  "Use only the pack facts and the traveler tags. Do not invent hours, coordinates, or costs."

const PACK_RELATIVE = join("kit", "data", "intown", "packs", "2026.08.1.json")

export function defaultPackPath() {
  return join(dirname(fileURLToPath(import.meta.url)), "..", "..", PACK_RELATIVE)
}

/**
 * Prompt and word cap from a pack object.
 *
 * Missing, blank, or non-positive values fall back to the 15-word line. The
 * interview questions also use the key `prompt`; this reads `reason_line` only.
 */
export function reasonRuleFromPack(pack) {
  const source = pack && typeof pack === "object" ? pack.reason_line : null
  const row = source && typeof source === "object" ? source : {}
  const max = Number(row.max_words)
  const prompt = typeof row.prompt === "string" ? row.prompt.trim() : ""
  return {
    maxWords: Number.isFinite(max) && max > 0 ? max : DEFAULT_MAX_WORDS,
    prompt: prompt || DEFAULT_PROMPT,
  }
}

/** Read the pack file when it is there. A missing or broken file uses the fallback. */
export function readReasonRule(path) {
  const file = path || defaultPackPath()
  if (!existsSync(file)) return reasonRuleFromPack(null)
  try {
    return reasonRuleFromPack(JSON.parse(readFileSync(file, "utf8")))
  } catch {
    return reasonRuleFromPack(null)
  }
}

export function parseIntownWorkerFlags(argv) {
  const parsed = parseAssetWorkerFlags(argv, {
    maxKey: "maxOptions",
    maxFlag: "--max-options",
    maxDefault: 1,
    providerId: process.env.TP_INTOWN_PROVIDER || "spacexai",
    leaseDefault: 20,
    clamp: true,
    hold: true,
  })
  parsed.force = Array.isArray(argv) && argv.includes("--force")
  return parsed
}

export function hasNonEmptyReason(row) {
  return Boolean(row && typeof row.reason === "string" && row.reason.trim().length > 0)
}

export function eligibleOptionRows(rows, force = false) {
  const list = Array.isArray(rows) ? rows : []
  if (force) return list.slice()
  return list.filter((row) => !hasNonEmptyReason(row))
}

export function needsInterestHydration(rows) {
  const list = Array.isArray(rows) ? rows : []
  return list.some(
    (row) =>
      row &&
      !Array.isArray(row.traveler_tags) &&
      (Boolean(row.window) || Boolean(row.scope))
  )
}

export function hydrateOptionTravelerTags(rows, interestRows) {
  const list = Array.isArray(rows) ? rows : []
  const interests = Array.isArray(interestRows) ? interestRows : []
  return list.map((row) => {
    if (!row || Array.isArray(row.traveler_tags)) return row
    const tags = []
    const winId = String(row.window || "").trim()
    const scopeId = String(row.scope || "").trim()
    for (const ir of interests) {
      if (!ir || !Array.isArray(ir.interest_tags)) continue
      const irWin = String(ir.window || "").trim()
      const irScope = String(ir.scope || "").trim()
      const matchWin = Boolean(winId && irWin && winId === irWin)
      const matchScope = Boolean(!irWin && scopeId && irScope && scopeId === irScope)
      if (!matchWin && !matchScope) continue
      for (const raw of ir.interest_tags) {
        const tag = String(raw || "").trim()
        if (tag && !tags.includes(tag)) tags.push(tag)
      }
    }
    return { ...row, traveler_tags: tags }
  })
}

/**
 * The only write this worker is allowed to make.
 *
 * `hold` is the provider flag or the pass flag. Either one keeps the reason
 * off the row. word_count wins when the provider sent a finite number;
 * otherwise the words are counted from the reason text.
 */
export function shouldPatchReason(result, maxWords, holdFlag) {
  if (holdFlag) return false
  if (!result || result.hold) return false
  if (typeof result.reason !== "string") return false
  const max = Number(maxWords)
  const limit = Number.isFinite(max) && max > 0 ? max : DEFAULT_MAX_WORDS
  const count = Number(result.word_count)
  const words = Number.isFinite(count) ? count : countWords(result.reason)
  return words <= limit
}

export function reasonPatch(result, maxWords, holdFlag) {
  if (!shouldPatchReason(result, maxWords, holdFlag)) return null
  return { reason: result.reason }
}

/**
 * One pass over intown_options rows.
 *
 * Rows without an id are skipped and do not consume the cap. A provider
 * error is logged and does not write. The patch is the reason field alone.
 */
export async function processQueue({
  rows,
  provider,
  maxOptions,
  hold,
  rule,
  updateRow,
}) {
  const limit = rule && rule.maxWords
  const prompt = rule && typeof rule.prompt === "string" ? rule.prompt : ""
  const capNumber = Number(maxOptions)
  const cap = Number.isFinite(capNumber) && capNumber > 0 ? capNumber : 1
  const log = []
  let processed = 0
  const list = Array.isArray(rows) ? rows : []
  for (const row of list) {
    if (processed >= cap) break
    if (!row || row.id == null || row.id === "") {
      log.push({ id: "", subject_key: "", result: "skipped", seconds: 0 })
      continue
    }
    const started = Date.now()
    let result
    try {
      result = await provider.generate({
        option: {
          id: row.option_id,
          title: row.title,
          kind: row.kind,
          tags: row.tags,
        },
        prompt,
        traveler_tags: row.traveler_tags || [],
        seed: row.seed,
        params: {},
      })
    } catch (err) {
      log.push({
        id: row.id,
        subject_key: row.option_id || "",
        result: "error",
        error: String(err && err.message ? err.message : err),
        seconds: 0,
      })
      processed += 1
      continue
    }
    const patch = reasonPatch(result, limit, hold)
    if (!patch) {
      log.push({
        id: row.id,
        subject_key: row.option_id || "",
        result: "hold",
        seconds: Math.round((Date.now() - started) / 1000),
      })
      processed += 1
      continue
    }
    await updateRow(row.id, patch)
    log.push({
      id: row.id,
      subject_key: row.option_id || "",
      result: "reason",
      seconds: Math.round((Date.now() - started) / 1000),
    })
    processed += 1
  }
  return { processed, log }
}
