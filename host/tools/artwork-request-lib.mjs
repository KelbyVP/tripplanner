/**
 * Create requested artwork rows (Brief 08).
 *
 *   node host/tools/artwork-request.mjs --subject days:<id> --role postcard
 *   node host/tools/artwork-request.mjs --subject days:<id> --role postcard --retry
 *   node host/tools/artwork-request.mjs --trip <id>
 *
 * Pure cores are exported so tests call functions, not a shell.
 */
import { createRequire } from "node:module"
import { join } from "node:path"
import { promptLib as lib, catalog } from "./artwork-hooks.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const coalesce = require(join(repoRoot(), "host/pb_hooks/pipeline/coalesce.js"))
const { ARTWORK_DESCRIPTOR } = require(join(repoRoot(), "host/pb_hooks/pipeline/descriptors.js"))

const LIVE = ["requested", "generating", "review", "approved", "published"]
const UNIQUE_LIVE = ["requested", "generating", "review", "approved"]

export function parseSubjectFlag(raw) {
  const s = String(raw || "")
  const i = s.indexOf(":")
  if (i < 1) return { ok: false, error: "subject must be collection:id" }
  return {
    ok: true,
    collection: s.slice(0, i),
    id: s.slice(i + 1),
  }
}

export function parseRequestFlags(argv) {
  const flags = { context: {}, retry: false }
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--subject") flags.subject = args[++i]
    else if (args[i] === "--role") flags.role = args[++i]
    else if (args[i] === "--retry") flags.retry = true
    else if (args[i] === "--as") flags.as = args[++i]
    else if (args[i] === "--prompt-override") flags.promptOverride = args[++i]
    else if (args[i] === "--trip") flags.trip = args[++i]
  }
  return flags
}

export function resolveCreatedBy(flags, env) {
  const as = flags && flags.as
  if (as) return { ok: true, createdBy: String(as) }
  const envId = env && env.TP_CREATED_BY
  if (envId) return { ok: true, createdBy: String(envId) }
  return {
    ok: false,
    error: "created_by required: pass --as <users id> or set TP_CREATED_BY",
  }
}

export function findLiveDuplicate(rows, subjectKey, role) {
  const list = Array.isArray(rows) ? rows : []
  return list.find(
    (r) =>
      r.subject_key === subjectKey &&
      r.role === role &&
      LIVE.includes(r.status)
  )
}

export function escapeFilterValue(value) {
  return String(value == null ? "" : value).replace(/\\/g, "\\\\").replace(/"/g, '\\"')
}

export function applyPbFilter(pb, expr, params) {
  if (pb && typeof pb.filter === "function") {
    return pb.filter(expr, params)
  }
  let out = String(expr || "")
  const map = params || {}
  for (const key of Object.keys(map)) {
    const token = "{:" + key + "}"
    out = out.split(token).join('"' + escapeFilterValue(map[key]) + '"')
  }
  return out
}

export function liveArtworkFilter(pb, subjectKey, role) {
  return applyPbFilter(
    pb,
    "subject_key = {:subject_key} && role = {:role}",
    { subject_key: subjectKey, role }
  )
}

export function buildRequestRecord({
  subject,
  collection,
  role,
  promptOverride,
  supersedes,
  attempt,
}) {
  const body = {
    subject_collection: collection,
    subject_id: subject && subject.id,
    role,
    prompt_override: promptOverride || "",
    supersedes: supersedes || "",
  }
  if (attempt != null && attempt !== "") body.attempt = attempt
  return body
}

export function refuseDuplicate(existing, subjectKey, role) {
  const verdict = coalesce.requestAsset(ARTWORK_DESCRIPTOR, {
    rows: existing,
    subjectKey,
    role,
  })
  if (verdict.ok) return { ok: true }
  return {
    ok: false,
    code: verdict.code,
    error: "live artwork already exists for " + subjectKey + " / " + role,
    id: verdict.id,
    subject_key: subjectKey,
  }
}

export function isLiveDuplicateError(result) {
  if (!result || result.ok !== false) return false
  return result.code === "LIVE_DUPLICATE"
}

export async function requestArtwork(pb, flags, createdBy) {
  if (flags && flags.trip) {
    return requestTrip(pb, flags, createdBy)
  }
  const parsed = parseSubjectFlag(flags && flags.subject)
  if (!parsed.ok) return parsed
  const spec = catalog.ARTWORK_OF[parsed.collection]
  if (!spec) {
    return { ok: false, error: "unknown subject collection " + parsed.collection }
  }
  if (!spec.roles.includes(flags.role)) {
    return { ok: false, error: "role not allowed: " + flags.role }
  }
  const actor = createdBy || (flags && flags.as)
  if (!actor) {
    return {
      ok: false,
      error: "created_by required: pass --as <users id> or set TP_CREATED_BY",
    }
  }
  const subject = await pb.collection(parsed.collection).getOne(parsed.id)
  const key = lib.subjectKey(parsed.collection, subject, spec)
  const existing = await pb.collection("artworks").getFullList({
    filter: liveArtworkFilter(pb, key, flags.role),
  })
  const live = findLiveDuplicate(existing, key, flags.role)
  if (live && !flags.retry) return refuseDuplicate(existing, key, flags.role)
  if (live && flags.retry && UNIQUE_LIVE.includes(live.status)) {
    return { ok: false, error: "cannot retry from status " + live.status }
  }
  const prior = live || existing
    .slice()
    .sort((a, b) => {
      const byAttempt = (b.attempt || 0) - (a.attempt || 0)
      if (byAttempt) return byAttempt
      // Final tiebreak (defect C46). This sort picks a WINNER -- `[0]` seeds
      // `supersedes` and the next `attempt` -- and several prior rows share an
      // attempt number routinely. Without this the retry chains off whichever
      // row PocketBase happened to return first. Ids are monotonic, so the
      // greater id is the later row.
      return String(b.id || "").localeCompare(String(a.id || ""))
    })[0]
  const body = buildRequestRecord({
    subject,
    collection: parsed.collection,
    role: flags.role,
    promptOverride: flags.promptOverride,
    supersedes: flags.retry && prior ? prior.id : "",
    attempt: flags.retry && prior ? (prior.attempt || 1) + 1 : undefined,
  })
  try {
    const row = await pb.collection("artworks").create({
      ...body,
      scope: subject.scope,
      created_by: actor,
    })
    return { ok: true, row }
  } catch (err) {
    return {
      ok: false,
      error: String(err && err.message ? err.message : err),
    }
  }
}

async function requestTrip(pb, flags, createdBy) {
  const spec = catalog.ARTWORK_OF.days
  if (!spec) return { ok: false, error: "unknown subject collection days" }
  const actor = createdBy || (flags && flags.as)
  if (!actor) {
    return {
      ok: false,
      error: "created_by required: pass --as <users id> or set TP_CREATED_BY",
    }
  }
  const days = await pb.collection("days").getFullList({
    filter: applyPbFilter(pb, "trip = {:trip}", { trip: flags.trip }),
  })
  const roles = flags.role ? [flags.role] : spec.roles
  const rows = []
  const skipped = []
  for (const day of days) {
    for (const role of roles) {
      if (!spec.roles.includes(role)) {
        return { ok: false, error: "role not allowed: " + role }
      }
      const result = await requestArtwork(
        pb,
        {
          subject: "days:" + day.id,
          role,
          promptOverride: flags.promptOverride,
          retry: flags.retry,
        },
        actor
      )
      if (!result.ok) {
        if (isLiveDuplicateError(result)) {
          skipped.push({
            id: result.id,
            dayId: day.id,
            role,
            subject_key: result.subject_key,
          })
          continue
        }
        return result
      }
      rows.push(result.row)
    }
  }
  return { ok: true, rows, skipped }
}
