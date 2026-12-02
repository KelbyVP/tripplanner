/**
 * Verify (and optionally rewrite) the timeline pack JSON vs its JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node host/tools/sync-timeline.mjs
 *   node host/tools/sync-timeline.mjs --write
 */
import path from "node:path"
import { createRequire } from "node:module"
import {
  activePackVersion,
  loadPackSchema,
  makeTwin,
  runTwinIfMain,
  validateAgainstSchema,
} from "./sync-pack-twin.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const root = repoRoot()
const PACK_VERSION = activePackVersion(
  path.join(root, "kit", "data", "timeline", "packs")
)
const HHMM = /^([01][0-9]|2[0-3]):([0-5][0-9])$/

function vocabulary() {
  const require = createRequire(import.meta.url)
  return require(path.join(root, "host", "pb_hooks", "vocabulary_pack.js"))
}

function minutes(value) {
  const m = HHMM.exec(String(value))
  return m ? Number(m[1]) * 60 + Number(m[2]) : null
}

function checkTemplate(issues, vocab, dayKind, draft, seenIds, seenKeys) {
  const id = draft && draft.template_id
  const where = dayKind + "." + (id || "(no template_id)")
  if (!id || typeof id !== "string") {
    issues.push(where + " has no template_id")
  } else if (seenIds.has(id)) {
    // The seed maps rows by template_id, so two rows sharing one would collapse
    // into a single occasion with whichever body was written last.
    issues.push("template_id " + id + " appears twice")
  } else {
    seenIds.add(id)
  }
  if (!draft || typeof draft !== "object") {
    issues.push(where + " is not an object")
    return
  }
  if (!draft.label || typeof draft.label !== "string") {
    issues.push(where + " has no label")
  }
  if (!draft.dress_code || typeof draft.dress_code !== "string") {
    issues.push(where + " has no dress_code")
  }
  for (const [field, list] of [
    ["kind", vocab.occasion_kinds],
    ["exposure", vocab.exposure],
    ["activity_level", vocab.activity_level],
  ]) {
    if (list.indexOf(draft[field]) < 0) {
      issues.push(where + " " + field + " " + JSON.stringify(draft[field]) +
        " is not in the vocabulary pack")
    }
  }
  const start = minutes(draft.start)
  const end = minutes(draft.end)
  if (start == null) issues.push(where + " start is not zero-padded HH:MM")
  if (end == null) issues.push(where + " end is not zero-padded HH:MM")
  if (start != null && end != null && start >= end) {
    issues.push(where + " start is not before end")
  }
  // occasionDraftKey is dayId|kind|start, so two drafts alike in both would be
  // one row on the day however many templates the pack lists.
  const key = dayKind + "|" + draft.kind + "|" + draft.start
  if (seenKeys.has(key)) {
    issues.push(where + " repeats the natural key " + key)
  }
  seenKeys.add(key)
}

const SCHEMA = loadPackSchema(path.join(root, "kit", "data", "timeline"))

export function validatePack(pack) {
  if (!pack || typeof pack !== "object") return validateAgainstSchema(pack, SCHEMA)
  const issues = []
  const vocab = vocabulary()
  const table = pack.occasion_templates
  if (!table || typeof table !== "object") {
    issues.push("occasion_templates is missing")
    return { ok: false, issues }
  }
  const seenIds = new Set()
  for (const dayKind of vocab.day_kinds) {
    const row = table[dayKind]
    if (!row || typeof row !== "object") {
      // The S19 defect exactly: `drive` and `rest` were legal day kinds the
      // if-chain never mentioned, so both produced nothing and the silence read
      // as "this kind has no occasions" rather than "nobody wrote them".
      issues.push("occasion_templates has no row for day kind " + dayKind)
      continue
    }
    const templates = row.templates
    if (!Array.isArray(templates)) {
      issues.push(dayKind + ".templates is not a list")
      continue
    }
    if (templates.length === 0 && !row.empty_reason) {
      issues.push(dayKind + " declares no occasions and gives no empty_reason")
      continue
    }
    const seenKeys = new Set()
    for (const draft of templates) {
      checkTemplate(issues, vocab, dayKind, draft, seenIds, seenKeys)
    }
  }
  for (const dayKind of Object.keys(table)) {
    if (vocab.day_kinds.indexOf(dayKind) < 0) {
      issues.push("occasion_templates names " + dayKind + ", which is not a day kind")
    }
  }
  const evening = pack.evening_dress
  if (!evening || typeof evening !== "object") {
    issues.push("evening_dress is missing")
  } else {
    if (!evening.dress_code || typeof evening.dress_code !== "string") {
      issues.push("evening_dress.dress_code is missing")
    }
    for (const [field, list] of [
      ["kinds", vocab.occasion_kinds],
      ["day_kinds", vocab.day_kinds],
    ]) {
      const values = evening[field]
      if (!Array.isArray(values) || values.length === 0) {
        issues.push("evening_dress." + field + " is missing or empty")
        continue
      }
      for (const value of values) {
        if (list.indexOf(value) < 0) {
          issues.push("evening_dress." + field + " names " + value +
            ", which is not in the vocabulary pack")
        }
      }
    }
  }
  return { ok: issues.length === 0, issues }
}

const twin = makeTwin({
  hashKeys: ["observed_on", "note", "evening_dress", "occasion_templates"],
  header: {
    brief: "Occasion template pack twin (TDD step 2b.2, gap S19).",
    dataRel: "kit/data/timeline/packs/",
    tool: "host/tools/sync-timeline.mjs",
  },
  banner: "sync-timeline",
  validatePack,
  paths() {
    return {
      jsonPath:
        process.env.TIMELINE_PACK_JSON ||
        path.join(root, "kit", "data", "timeline", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.TIMELINE_PACK_JS ||
        path.join(root, "host", "pb_hooks", "timeline_pack.js"),
      packVersion: PACK_VERSION,
    }
  },
})

export const HASH_KEYS = twin.HASH_KEYS
export const stableStringify = twin.stableStringify
export const contentHash = twin.contentHash
export const comparePacks = twin.comparePacks
export const defaultPaths = twin.defaultPaths
export const loadJsonPack = twin.loadJsonPack
export const loadJsPack = twin.loadJsPack
export const writeJsTwin = twin.writeJsTwin
export const runSync = twin.run

runTwinIfMain(import.meta.url, twin)
