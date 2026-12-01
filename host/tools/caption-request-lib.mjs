/**
 * Create requested caption rows (Brief 09).
 *
 *   node host/tools/caption-request.mjs --subject days:<id>
 *   node host/tools/caption-request.mjs --subject days:<id> --retry
 *   node host/tools/caption-request.mjs --subject days:<id> --override "We sat on the rail."
 *   node host/tools/caption-request.mjs --trip <id>
 *
 * --override is the finished sentence, not an artwork-style prompt.
 * Pure cores are exported so tests call functions, not a shell.
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { parseSubjectFlag, resolveCreatedBy, escapeFilterValue, applyPbFilter } from "./artwork-request-lib.mjs"
import { captionLib, voicePack as voice, catalog } from "./caption-hooks.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const coalesce = require(join(root, "host/pb_hooks/pipeline/coalesce.js"))
const load = require(join(root, "host/pb_hooks/pipeline/load.js"))
const descriptors = require(join(root, "host/pb_hooks/pipeline/descriptors.js"))
const resolve = require(join(root, "host/pb_hooks/pipeline/resolve.js"))

/**
 * The coalescing decision is the HOOK's, not a second copy of it (invariant
 * I3). This tool used to reach into the retired per-subject caption library for
 * findLastGood and decideEnqueue; when that library and the hook drifted, the
 * tool and the server disagreed about whether a caption already existed, with
 * no error either side.
 */
const DESCRIPTOR = descriptors.CAPTION_DESCRIPTOR

/** captions is the only collection here, so an untyped row is a hero row. */
function thinRows(rows) {
  const out = []
  for (const raw of rows || []) {
    const row = load.thinRow(raw, DESCRIPTOR.rowFields)
    if (!row) continue
    out.push(row.role ? row : { ...row, role: DESCRIPTOR.role })
  }
  return out
}

function coalesceContext(trip, subjectKey, factsHash) {
  return {
    subjectKey: subjectKey,
    role: DESCRIPTOR.role,
    liveStatuses: DESCRIPTOR.liveStatuses,
    lastGoodStatuses: DESCRIPTOR.lastGoodStatuses,
    factsHash: String(factsHash || ""),
    partitionField: DESCRIPTOR.partitionField,
    partition: trip || "",
  }
}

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
  const thin = thinRows(rows)
  const ctx = coalesceContext(trip, subjectKey, factsHash)
  // --retry is the operator overriding the hash test, not a second policy: it
  // still supersedes last-good exactly the way the engine would.
  if (retry) {
    const last = coalesce.findByStatus(thin, ctx, DESCRIPTOR.lastGoodStatuses)
    return { action: "create", supersedes: last && last.id }
  }
  return coalesce.requestAsset(DESCRIPTOR, {
    rows: thin,
    subjectKey,
    role: DESCRIPTOR.role,
    partition: trip || "",
    factsHash,
  }).decision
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
  const key = captionLib.subjectKey("days", { date: resolve.dateIso(day.date) }, spec)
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
        date: resolve.dateIso(day.date),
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
