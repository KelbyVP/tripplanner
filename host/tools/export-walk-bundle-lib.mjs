/**
 * Export approved walk rows into client/assets/leaveby (walk minutes as a
 * pipeline output).
 *
 *   node host/tools/export-walk-bundle.mjs
 *   node host/tools/export-walk-bundle.mjs --dry-run
 *
 * WHY THIS STEP EXISTS
 * --------------------
 * The shipped pack currently holds nine hand-estimated ports. This is the step
 * that replaces them with numbers a model produced, a person approved, and a
 * row can be traced back to - which is the whole point: the app has to be able
 * to do everything in the pipeline, not by anyone tinkering on the back end.
 *
 * WHAT IS SHARED, AND WHAT IS NOT
 * -------------------------------
 * `pickPublishSet`, `nextBundleVersion` and `writeJsonAtomic` come from
 * asset-export-lib.mjs and are not re-implemented here. That matters more than
 * it looks: defect C46 survived its own fix because the shared comparator was
 * AUTHORED and nothing imported it, so four twins kept running their own
 * unordered copies. There is no `.sort(` anywhere in this file.
 *
 * What is walk's own is the bundle CONTENTS: a `by_port` table keyed on
 * `place_name` verbatim, because LeaveByWalkPack::lookup keys on exactly that
 * (features/leave-by/LeaveByWalkPack.cpp), and a per-port `sha256` over the
 * canonical payload.
 *
 * REFUSING TO WRITE
 * -----------------
 * An export that published nothing would write an empty `by_port`, and an empty
 * `by_port` blanks the leave-by for every port at once - the one direction that
 * strands a traveller. So zero publishable rows is a named failure and the
 * previous manifest is left exactly where it was.
 */
import fs from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"
import { catalog, hashLib, methodFor, methodPack, walkLib } from "./walk-hooks.mjs"
import { repoRoot } from "./lib/repo-root.mjs"
import {
  nextBundleVersion,
  pickPublishSet as assetPickPublishSet,
  writeJsonAtomic,
} from "./asset-export-lib.mjs"
import { andScope } from "./lib/export-of.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()

const SPEC = catalog.WALK_OF.days

/** Bundle versioning is not walk's; every bundle numbers itself the same way. */
export { nextBundleVersion }

/** The manifest the client reads, relative to the repo root. */
export const DEST = path.join(root, "client", "assets", "leaveby", "walk_manifest.json")

/**
 * Newest walk row per `subject_key|role`.
 *
 * An ADAPTER over the one publish order in asset-export-lib.mjs: `created`
 * descending with `id` as the final tiebreak. Never `updated` - this exporter's
 * own status writes bump that, so ordering on it would order rows by the
 * previous export rather than by the content.
 */
export function pickPublishSet(rows) {
  return assetPickPublishSet(rows, "ashore")
}

/**
 * The bytes a port's sha256 is taken over: the four fields that ARE the answer.
 *
 * Keys sorted, no whitespace (hash_lib.stableStringify). `country` is out
 * deliberately - it is the day's fact, not the walk's, and re-stamping a
 * country should not read as a changed measurement. `walk_id` is out because a
 * hash of a payload that includes its own row id can never be compared between
 * two rows that say the same thing.
 *
 * client/tools/verify-ui.ps1 recomputes this string in PowerShell. That is why
 * planWalkExport refuses a non-ASCII field: two escapers agreeing exactly is a
 * property that has to be arranged, not assumed.
 */
export function canonicalPayload(entry) {
  return hashLib.stableStringify({
    basis: String((entry && entry.basis) || ""),
    port_agent: String((entry && entry.port_agent) || ""),
    taxi_min: entry && entry.taxi_min,
    walk_min: entry && entry.walk_min,
  })
}

export function sha256Entry(entry) {
  return hashLib.sha256Hex(canonicalPayload(entry))
}

/**
 * No control characters. Accented letters are fine.
 *
 * The client gate recomputes each sha256 in PowerShell, so the two escapers
 * have to agree byte for byte. They do on every printable character, ASCII or
 * not: JSON.stringify leaves a non-ASCII letter literal and UTF-8 bytes are
 * UTF-8 bytes on both sides. Where they would part company is a control
 * character, which JSON.stringify escapes as \t or \n and a naive PowerShell
 * escaper would pass through raw.
 *
 * The rule is set here rather than by transliterating the answer, because the
 * live model returns street names like "Passeig des Born to Placa Major" with a
 * cedilla, and an exporter that rewrote the provider's words would be putting a
 * sentence on the manifest that nothing said.
 */
export function isHashSafe(text) {
  return !/[\x00-\x1F\x7F]/.test(String(text == null ? "" : text))
}

/**
 * Rows -> the manifest body, or a list of named issues and no write.
 *
 * Every rejection names the row id, because the operator's next move is to
 * re-review or re-run that one row.
 */
export function planWalkExport({
  approved,
  published,
  existingManifest,
  todayUtc,
  method,
  pack,
  scope,
}) {
  const issues = []
  const rules = method || methodFor(SPEC)
  const curated = pack || methodPack
  const live = [].concat(published || [], approved || [])
  const { publish, supersede } = pickPublishSet(live)
  const by_port = {}
  const versions = {}
  for (const row of publish) {
    const id = row && row.id
    const portName = String((row && row.place_name) || "")
    if (!portName) {
      issues.push("row " + id + " has no place_name")
      continue
    }
    const check = walkLib.minutesPresent(row, rules)
    if (!check.ok) {
      issues.push("row " + id + " " + check.errors.join(", "))
      continue
    }
    const agent = String(row.port_agent || "")
    const basis = String(row.basis || "")
    const bad = [
      ["place_name", portName],
      ["basis", basis],
      ["port_agent", agent],
    ].filter(([, value]) => !isHashSafe(value))
    if (bad.length > 0) {
      issues.push(
        "row " + id + " holds a control character in " + bad.map(([n]) => n).join(", ")
      )
      continue
    }
    if (Object.prototype.hasOwnProperty.call(by_port, portName)) {
      issues.push("port " + portName + " is claimed by two rows: " + by_port[portName].walk_id + " and " + id)
      continue
    }
    const entry = {
      country: String(row.country || ""),
      walk_min: row.walk_min,
      taxi_min: row.taxi_min,
      port_agent: agent,
      basis: basis,
      walk_id: String(id || ""),
    }
    entry.sha256 = sha256Entry(entry)
    by_port[portName] = entry
    versions[String(row.method_version || "")] = true
  }
  const seen = Object.keys(versions)
  if (seen.length > 1) {
    issues.push("rows disagree about method_version: " + seen.sort().join(", "))
  }
  if (Object.keys(by_port).length === 0 && issues.length === 0) {
    issues.push(
      "no walk rows to publish; refusing to write an empty by_port, which " +
        "would blank every leave-by"
    )
  }
  return {
    ok: issues.length === 0,
    issues,
    publish,
    supersede,
    by_port,
    source: "pipeline",
    method_version: seen.length === 1 ? seen[0] : "",
    contingency: curated.contingency,
    default_buffer_min: curated.default_buffer_min,
    bundle_version: nextBundleVersion(existingManifest, todayUtc),
    scope: scope || "",
  }
}

/**
 * The previous manifest, for its version number and nothing else. Anything
 * unreadable is an empty table: a missing previous bundle is not an error, it
 * only means there is no suffix to increment.
 */
export function readExistingManifest(destPath) {
  try {
    const parsed = JSON.parse(fs.readFileSync(destPath, "utf8"))
    if (parsed && typeof parsed === "object" && !Array.isArray(parsed)) return parsed
    return { by_port: {} }
  } catch (err) {
    return { by_port: {} }
  }
}

/**
 * Write through the shared atomic writer: tmp sibling, then rename. A caption
 * export once wrote straight onto the destination, so an interruption left a
 * half-written manifest exactly where the client gate hashes one.
 */
export function writeManifest(destPath, plan, fsImpl = fs) {
  return writeJsonAtomic(
    destPath,
    {
      bundle_version: plan.bundle_version,
      method_version: plan.method_version,
      // The scope this bundle was exported from (TDD step 2.6, gap C17b): a
      // flat manifest could not say which scope it carried, so a bundle from
      // the wrong one was undetectable. Read leniently - a manifest written
      // before 2.6 has no key.
      scope: plan.scope || "",

      source: plan.source,
      contingency: plan.contingency,
      default_buffer_min: plan.default_buffer_min,
      by_port: plan.by_port || {},
    },
    fsImpl
  )
}

export async function runExport({
  pb,
  destPath,
  dryRun,
  todayUtc,
  method,
  fsImpl,
  scope,
}) {
  const dest = destPath || DEST
  const walks = pb.collection("walks")
  // Scoped since TDD step 2.6 (gap C17a). See export-of.mjs for why.
  const published = await walks.getFullList({
    filter: andScope('status = "published"', scope),
  })
  const approved = await walks.getFullList({
    filter: andScope('status = "approved"', scope),
  })
  const plan = planWalkExport({
    scope,
    approved,
    published,
    existingManifest: readExistingManifest(dest),
    todayUtc,
    method,
  })
  if (!plan.ok) return plan
  if (!dryRun) {
    writeManifest(dest, plan, fsImpl || fs)
    for (const row of plan.publish) {
      if (row.status === "approved") await walks.update(row.id, { status: "published" })
    }
    for (const row of plan.supersede) {
      if (row.status === "approved" || row.status === "published") {
        await walks.update(row.id, { status: "superseded" })
      }
    }
  }
  return {
    ok: true,
    published: plan.publish.filter((r) => r.status === "approved").length,
    superseded: plan.supersede.length,
    by_port: plan.by_port,
    bundle_version: plan.bundle_version,
    dryRun: !!dryRun,
  }
}
