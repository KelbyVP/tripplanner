/**
 * Create requested walk rows.
 *
 *   node host/tools/walk-request.mjs --subject days:<id> --as <users id>
 *   node host/tools/walk-request.mjs --trip <id> --as <users id>
 *   node host/tools/walk-request.mjs --trip <id> --limit 1
 *
 * Pure cores are exported so tests call functions, not a shell.
 *
 * WHAT THIS TOOL OWNS, AND WHAT IT DOES NOT
 * -----------------------------------------
 * It does NOT own the coalescing decision. That is the hook engine's, read out
 * of `pipeline/coalesce.js` and `WALK_DESCRIPTOR`, so the tool and the server
 * cannot disagree about whether a walk row already exists - the seam caption
 * already uses. It does not own the prompt either: `walk_lib.fillWalkCreate`
 * stamps prompt, hash, method version and seed for the engine and for this tool
 * alike.
 *
 * It owns exactly one thing the engine deliberately does not: the day kind's
 * `has_departure_deadline` flag, read out of `day_kind_lib.js`.
 * The engine's eligibility gate is truthiness over `requiredValues`
 * ["trip","place_name","country","all_aboard"], and over the reference itinerary
 * it enqueues NINE rows: every sea day carries no country, and New York
 * (embark) and Barcelona (disembark) carry a country but no all-aboard time, so
 * the fourth name drops them (tests/walk/enqueue.test.js pins the nine).
 *
 * What the flag test still buys, therefore, is the one row the engine
 * deliberately accepts: an embark or disembark day whose all_aboard has been
 * filled in. Truthiness cannot tell that row from a shore call, and it is not
 * meant to - a gate made of field names has no business knowing what an embark
 * day is. The tool refuses it, because walk minutes are what a countdown back to
 * the conveyance is made of, and neither of those kinds runs one.
 *
 * That gate was `kind === "port"`, written out twice, until the C43 sweep grew
 * to cover `host/tools` as well as `host/pb_hooks` and found it. The flag reads
 * the same nine ports on this itinerary; what it stops doing is deciding by a
 * spelling that only a cruise has.
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  parseSubjectFlag,
  resolveCreatedBy,
  escapeFilterValue,
  applyPbFilter,
} from "./artwork-request-lib.mjs"
import { walkLib, catalog, methodFor, dayKindLib } from "./walk-hooks.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const coalesce = require(join(root, "host/pb_hooks/pipeline/coalesce.js"))
const load = require(join(root, "host/pb_hooks/pipeline/load.js"))
const descriptors = require(join(root, "host/pb_hooks/pipeline/descriptors.js"))

const DESCRIPTOR = descriptors.WALK_DESCRIPTOR
const SPEC = catalog.WALK_OF.days

export { parseSubjectFlag, resolveCreatedBy, escapeFilterValue, applyPbFilter }

function asId(value) {
  if (value == null) return ""
  if (typeof value === "string") return value
  if (typeof value === "object" && value.id) return String(value.id)
  return String(value)
}

export function parseWalkFlags(argv) {
  const flags = { limit: null }
  const args = Array.isArray(argv) ? argv : []
  for (let i = 0; i < args.length; i++) {
    if (args[i] === "--subject") flags.subject = args[++i]
    else if (args[i] === "--trip") flags.trip = args[++i]
    else if (args[i] === "--as") flags.as = args[++i]
    else if (args[i] === "--limit") {
      const n = Number(args[++i])
      flags.limit = Number.isFinite(n) && n >= 0 ? n : null
    }
  }
  return flags
}

/**
 * How a refusal names the day it means.
 *
 * `requestTrip` aborts the whole pass on the first ineligible day, so this
 * string is the only thing pointing at the row to fix; without it the operator
 * opens seventeen day rows by hand. The id is what a fix needs and the port
 * name (or the date, on a day that has none) is what a person recognizes.
 */
function dayLabel(day) {
  const bits = []
  const id = asId(day.id)
  if (id) bits.push("days:" + id)
  const where = String(day.place_name || day.date || "")
  if (where) bits.push(where)
  return bits.length ? bits.join(" ") + ": " : ""
}

/**
 * Is this day one a traveler walks into town from?
 *
 * Two refusals, in this order and for two different reasons. The day kind's
 * FLAG is the tool's own gate and comes first, so an embark day is refused for
 * having no departure deadline rather than passing whenever its all-aboard time
 * happens to be filled in - the one row the engine's truthiness gate accepts and
 * this tool must not. `requiredValues` is the ENGINE's gate, quoted verbatim, so
 * a day the engine would silently skip fails here with the reason spelled out
 * instead.
 */
export function walkEligibility(day) {
  if (!day) return { ok: false, error: "day is missing" }
  const kind = String(day.kind || "")
  if (!dayKindLib.hasDepartureDeadline(kind)) {
    return {
      ok: false,
      error:
        'day kind is "' +
        kind +
        '", which runs no countdown back to the conveyance; walk minutes are ' +
        "requested for days that do",
    }
  }
  const names = DESCRIPTOR.requiredValues || []
  const missing = names.filter((n) => !asId(day[n]))
  if (missing.length) {
    return {
      ok: false,
      error:
        dayLabel(day) +
        "walks requires " +
        names.join(", ") +
        "; this day is missing " +
        missing.join(", "),
    }
  }
  return { ok: true }
}

/**
 * The days that run a countdown back to the conveyance. Everything else is not
 * this tool's. On the cruise vocabulary that is the port calls, unchanged.
 */
export function eligibleDays(days) {
  return (Array.isArray(days) ? days : []).filter(
    (d) => d && dayKindLib.hasDepartureDeadline(String(d.kind || ""))
  )
}

/** walks is the only collection here, so an untyped row carries the role. */
function thinRows(rows) {
  const out = []
  for (const raw of rows || []) {
    const row = load.thinRow(raw, DESCRIPTOR.rowFields)
    if (!row) continue
    out.push(row.role ? row : { ...row, role: DESCRIPTOR.role })
  }
  return out
}

/**
 * The hook's decision, not a second copy of it. `skip-if-live` reads
 * `liveStatuses` off the descriptor, so `rejected` and `failed` are absent from
 * it here for the same reason they are absent from it on the server.
 */
function coalesceContext(trip, subjectKey) {
  return {
    subjectKey: subjectKey,
    role: DESCRIPTOR.role,
    liveStatuses: DESCRIPTOR.liveStatuses,
    lastGoodStatuses: DESCRIPTOR.lastGoodStatuses,
    factsHash: "",
    partitionField: DESCRIPTOR.partitionField,
    partition: trip || "",
  }
}

export function decideWalkRequest(rows, trip, subjectKey) {
  return coalesce.decide(
    thinRows(rows),
    DESCRIPTOR.coalescePolicy,
    coalesceContext(trip, subjectKey)
  )
}

/**
 * The row a `noop` decision is deferring to.
 *
 * `skip-if-live` answers `{action:"noop"}` with no id - the engine has nothing
 * to do with the blocking row, so it never looks it up. A person running the
 * tool does: "SKIP" without the id of the row that already holds the key is a
 * line nobody can act on.
 */
export function liveWalkRow(rows, trip, subjectKey) {
  return coalesce.findByStatus(
    thinRows(rows),
    coalesceContext(trip, subjectKey),
    DESCRIPTOR.liveStatuses
  )
}

/**
 * The create body, field for field out of the descriptor.
 *
 * Walking `stampFields` rather than listing them is what keeps this tool and
 * the engine's `write()` writing the same row: a field added to the descriptor
 * arrives on both sides at once, which is precisely what did NOT happen when
 * `artworks` got autodate columns and `captions` did not.
 */
export function buildWalkRecord({ day, filled, tripId, scope, createdBy }) {
  const body = {
    subject_collection: "days",
    subject_id: day && day.id ? String(day.id) : "",
    role: DESCRIPTOR.role,
    scope: asId(scope),
    created_by: asId(createdBy),
  }
  for (const name of DESCRIPTOR.stampFields) {
    if (name === "trip") {
      body.trip = asId(tripId)
      continue
    }
    if (Object.prototype.hasOwnProperty.call(filled, name)) body[name] = filled[name]
  }
  return body
}

function liveWalkFilter(pb, tripId, key) {
  return applyPbFilter(
    pb,
    "trip = {:trip} && subject_key = {:key} && role = {:role}",
    { trip: tripId, key: key, role: DESCRIPTOR.role }
  )
}

/**
 * One day -> at most one requested walk row.
 *
 * `method` is threaded in rather than looked up here so the curation error the
 * fill guards against is reachable: a pack entry that exists but asks nothing
 * renders an empty prompt, and a walk row with an empty prompt would reach a
 * provider as "answer this: " and come back with a plausible invention.
 */
async function requestOneDay(pb, day, createdBy, method) {
  const gate = walkEligibility(day)
  if (!gate.ok) return gate
  const tripId = asId(day.trip)
  const key = walkLib.subjectKey("days", day, SPEC)
  const existing = await pb
    .collection(DESCRIPTOR.collection)
    .getFullList({ filter: liveWalkFilter(pb, tripId, key) })
  const decision = decideWalkRequest(existing, tripId, key)
  if (decision.action === "noop") {
    const live = liveWalkRow(existing, tripId, key)
    return {
      ok: true,
      rows: [],
      skipped: [{ id: (live && live.id) || decision.id || "", subject_key: key }],
    }
  }
  const filled = walkLib.fillWalkCreate(
    {
      subject_collection: "days",
      subject_id: day.id,
      role: DESCRIPTOR.role,
      place_name: day.place_name,
      country: day.country,
      date: day.date,
    },
    SPEC,
    method
  )
  if (!filled.ok) {
    return { ok: false, error: (filled.errors || []).join(", ") }
  }
  const body = buildWalkRecord({
    day,
    filled,
    tripId,
    scope: day.scope,
    createdBy,
  })
  try {
    const row = await pb.collection(DESCRIPTOR.collection).create(body)
    return { ok: true, rows: [row], skipped: [] }
  } catch (err) {
    return { ok: false, error: String(err && err.message ? err.message : err) }
  }
}

async function requestTrip(pb, flags, createdBy, method) {
  const days = await pb.collection("days").getFullList({
    filter: applyPbFilter(pb, "trip = {:trip}", { trip: flags.trip }),
  })
  const rows = []
  const skipped = []
  const cap = flags.limit == null ? Infinity : flags.limit
  for (const day of eligibleDays(days)) {
    if (rows.length >= cap) break
    const result = await requestOneDay(
      pb,
      { ...day, trip: day.trip || flags.trip },
      createdBy,
      method
    )
    // A trip pass either enqueues the whole itinerary or says why it cannot.
    // Half a trip's walk rows is worse than none: the missing ports look
    // reviewed-and-rejected rather than never asked.
    if (!result.ok) return result
    rows.push(...result.rows)
    skipped.push(...result.skipped)
  }
  return { ok: true, rows, skipped }
}

export async function requestWalk(pb, flags, createdBy, deps) {
  const actor = createdBy || (flags && flags.as)
  if (!actor) {
    return {
      ok: false,
      error: "created_by required: pass --as <users id> or set TP_CREATED_BY",
    }
  }
  const method = (deps && deps.method) || methodFor(SPEC)
  if (flags && flags.trip) return requestTrip(pb, flags, actor, method)
  const parsed = parseSubjectFlag(flags && flags.subject)
  if (!parsed.ok) return parsed
  if (parsed.collection !== "days") {
    return { ok: false, error: "subject collection must be days" }
  }
  let day
  try {
    day = await pb.collection("days").getOne(parsed.id)
  } catch (err) {
    return { ok: false, error: "subject not found: " + parsed.id }
  }
  return requestOneDay(pb, day, actor, method)
}
