/**
 * Create requested caption rows (Brief 09).
 *
 *   node tools/caption-request.mjs --subject days:<id>
 *   node tools/caption-request.mjs --subject days:<id> --retry
 *   node tools/caption-request.mjs --subject days:<id> --override "We sat on the rail."
 *   node tools/caption-request.mjs --trip <id>
 *
 * --override is the finished sentence, not an artwork-style prompt.
 * Pure cores are exported so tests call functions, not a shell.
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { parseSubjectFlag, resolveCreatedBy, escapeFilterValue, applyPbFilter } from "./artwork-request-lib.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const captionLib = require(join(root, "pb/pb_hooks/caption_lib.js"))
const enqueueLib = require(join(root, "pb/pb_hooks/pipeline/enqueue.js"))
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))
const voice = require(join(root, "pb/pb_hooks/caption_voice_pack.js"))

export { parseSubjectFlag, resolveCreatedBy }

export function parseCaptionFlags(argv) {
  const flags = { retry: false, hold: false }
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--subject") flags.subject = args[++i]
    else if (args[i] === "--trip") flags.trip = args[++i]
    else if (args[i] === "--retry") flags.retry = true
    else if (args[i] === "--override") flags.override = args[++i]
    else if (args[i] === "--hold") flags.hold = true
    else if (args[i] === "--as") flags.as = args[++i]
  }
  return flags
}

export function pickRequested(rows) {
  const list = Array.isArray(rows) ? rows : []
  return list.filter((r) => {
    if (!r || r.status !== "requested") return false
    if (r.prompt_source === "override") return false
    if (r.text) return false
    return true
  })
}

export function decideCaptionRequest(rows, factsHash, trip, subjectKey, retry) {
  if (retry) {
    const last = enqueueLib.findLastGood(rows, trip, subjectKey, "hero")
    return { action: "create", supersedes: last && last.id }
  }
  return enqueueLib.decideEnqueue({
    rows: rows,
    factsHash: factsHash,
    trip: trip,
    subjectKey: subjectKey,
    role: "hero",
  })
}

export function validateOverride(text, placeTokens) {
  if (text == null || String(text).trim() === "") {
    return { ok: false, error: "override is empty" }
  }
  const gated = captionLib.uniquenessCheck(text, [], {
    voice: voice,
    placeTokens: placeTokens || [],
  }, "override")
  if (!gated.ok) {
    return { ok: false, error: (gated.reasons || []).join(", "), reasons: gated.reasons }
  }
  return { ok: true, text: gated.text }
}

export function buildCaptionRecord({ subjectId, override, hold, supersedes }) {
  const body = {
    subject_collection: "days",
    subject_id: subjectId,
    role: "hero",
    prompt_override: override || "",
  }
  if (hold) body.review_note = "hold"
  if (supersedes) body.supersedes = supersedes
  return body
}

export async function requestCaption(pb, flags, createdBy) {
  const parsed = parseSubjectFlag(flags && flags.subject)
  if (!parsed.ok) return parsed
  if (parsed.collection !== "days") {
    return { ok: false, error: "subject collection must be days" }
  }
  let day
  try {
    day = await pb.collection("days").getOne(parsed.id)
  } catch (err) {
    return { ok: false, error: "subject not found" }
  }
  const spec = catalog.CAPTION_OF.days
  const key = captionLib.subjectKey("days", { date: String(day.date || "").slice(0, 10) }, spec)
  const tripId = typeof day.trip === "string" ? day.trip : day.trip && day.trip.id
  const filter = applyPbFilter(
    pb,
    "trip = {:trip} && subject_key = {:key} && role = {:role}",
    { trip: tripId, key: key, role: "hero" }
  )
  const existing = await pb.collection("captions").getFullList({ filter })
  if (flags.override) {
    const tokens = captionLib.placeTokens(
      {
        date: String(day.date || "").slice(0, 10),
        kind: day.kind,
        place_name: day.place_name,
        country: day.country,
      },
      []
    )
    const check = validateOverride(flags.override, tokens)
    if (!check.ok) return check
  }
  const factsHash = "live"
  const decision = decideCaptionRequest(
    existing,
    factsHash,
    tripId,
    key,
    !!flags.retry
  )
  const actor = createdBy
  if (decision.action === "noop" && !flags.override) {
    return { ok: true, skipped: [{ id: decision.id, subject_key: key }], rows: [] }
  }
  if (decision.action === "restamp" && !flags.override) {
    const updated = await pb.collection("captions").update(decision.id, {
      created_by: actor,
    })
    return { ok: true, rows: [updated], restamped: true }
  }
  const body = buildCaptionRecord({
    subjectId: day.id,
    override: flags.override,
    hold: flags.hold,
    supersedes: decision.supersedes,
  })
  body.scope = typeof day.scope === "string" ? day.scope : day.scope && day.scope.id
  body.created_by = actor
  try {
    const row = await pb.collection("captions").create(body)
    return { ok: true, rows: [row] }
  } catch (err) {
    return {
      ok: false,
      error: (err && err.message) || String(err),
    }
  }
}

export { escapeFilterValue, applyPbFilter }
