/**
 * The derivation engine, seen through the shape days_caption_lib.js used to
 * expose.
 *
 * That library was the caption twin of the two artwork enqueue libraries: its
 * own asId, fieldValue, projection, key match, fail-closed list read, thin
 * create body and 15-line stamp block, written a third time. It is gone
 * (invariant I3). Every assertion the caption suites made about it still runs,
 * unchanged, against pb_hooks/pipeline/ — only the module that answers them
 * moved.
 *
 * Nothing below is caption-specific logic. Each name is the engine called with
 * CAPTION_DESCRIPTOR, and every difference from artwork that the old library
 * hard-coded — day keying, the trip partition, pending-only live rows,
 * restamp-and-supersede — arrives as descriptor and catalog data.
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const engine = require(join(hooksDir, "pipeline/enqueue.js"))
const resolveLib = require(join(hooksDir, "pipeline/resolve.js"))
const load = require(join(hooksDir, "pipeline/load.js"))
const coalesce = require(join(hooksDir, "pipeline/coalesce.js"))
const contextLib = require(join(hooksDir, "pipeline/context.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))
const defaultCatalog = require(join(hooksDir, "catalog.js"))
const defaultPrompt = require(join(hooksDir, "assets/caption_lib.js"))

export const DESCRIPTOR = descriptors.CAPTION_DESCRIPTOR
export const HOOKS_DIR = hooksDir

const SUBJECT = "days"
const SPEC = defaultCatalog.CAPTION_OF[SUBJECT]
/** Every status the coalescer reasons about: pending plus last-good (K25). */
const ALL_STATUSES = DESCRIPTOR.liveStatuses.concat(DESCRIPTOR.lastGoodStatuses)

/** captions is the only collection here, so an untyped row is a hero row. */
function thin(record) {
  const row = load.thinRow(record, DESCRIPTOR.rowFields)
  if (!row) return null
  return row.role ? row : { ...row, role: DESCRIPTOR.role }
}

function thinAll(rows) {
  return (rows || []).map(thin).filter(Boolean)
}

function ctx(trip, subjectKey, role, factsHash) {
  return {
    subjectKey: subjectKey,
    role: role || DESCRIPTOR.role,
    liveStatuses: DESCRIPTOR.liveStatuses,
    lastGoodStatuses: DESCRIPTOR.lastGoodStatuses,
    factsHash: String(factsHash || ""),
    partitionField: DESCRIPTOR.partitionField,
    partition: trip || "",
  }
}

export const lib = {
  PENDING: DESCRIPTOR.liveStatuses,
  LAST_GOOD: DESCRIPTOR.lastGoodStatuses,
  ROLE: DESCRIPTOR.role,

  asId: resolveLib.asId,
  fieldValue: resolveLib.fieldValue,
  dateIso: resolveLib.dateIso,

  rowPlain: (record) => thin(record),

  sameKey: (row, trip, subjectKey, role) =>
    coalesce.matches(row, ctx(trip, subjectKey, role)),

  findPending: (rows, trip, subjectKey, role) =>
    coalesce.findByStatus(thinAll(rows), ctx(trip, subjectKey, role), DESCRIPTOR.liveStatuses),

  findLastGood: (rows, trip, subjectKey, role) =>
    coalesce.findByStatus(thinAll(rows), ctx(trip, subjectKey, role), DESCRIPTOR.lastGoodStatuses),

  decideEnqueue: (input) => {
    const o = input || {}
    return coalesce.decide(
      thinAll(o.rows),
      DESCRIPTOR.coalescePolicy,
      ctx(o.trip, o.subjectKey || "", o.role, o.factsHash)
    )
  },

  thinCreateBody: (day, supersedes) => {
    const body = engine.thinCreateBody(DESCRIPTOR, SUBJECT, day)
    if (supersedes) body.supersedes = String(supersedes)
    return body
  },

  /** The day projection is catalog data now: CAPTION_OF.days.project. */
  dayPlain: (record) => resolveLib.project(record, SPEC),

  /** Still fails closed (gap C4): an empty list is "none", a raise is a raise. */
  loadCaptionRows: (app, trip, subjectKey) =>
    load.loadLiveRows(
      app,
      DESCRIPTOR.collection,
      subjectKey,
      DESCRIPTOR.role,
      ALL_STATUSES,
      DESCRIPTOR.liveQuery,
      {
        partitionField: DESCRIPTOR.partitionField,
        partition: trip || "",
        extras: DESCRIPTOR.rowFields,
      }
    ),

  /** The trip-wide snapshot envelope: CAPTION_OF.days.sources (K23). */
  buildContext: (app, day, captionLib) =>
    contextLib.build(app, DESCRIPTOR, SPEC, SUBJECT, day, captionLib || defaultPrompt, day),

  enqueueHeroCaption: (app, dayRecord, captionLib, catalog) =>
    engine.enqueue(app, DESCRIPTOR, SUBJECT, dayRecord, null, {
      promptLib: captionLib || defaultPrompt,
      catalog: catalog || defaultCatalog,
    }),

  /** An occasion is a dirty signal, not a subject: CAPTION_OF.days.dirtySignals. */
  loadParentDayFromOccasion: (app, record) =>
    load.loadParent(app, record, {
      field: SPEC.dirtySignals[0].field,
      collection: SUBJECT,
      onMissing: "open",
    }),
}
