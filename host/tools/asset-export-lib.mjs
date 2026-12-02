/**
 * Shared export plumbing for every asset bundle (invariant I3, asset level).
 *
 * `pickPublishSet` and `nextBundleVersion` were held twice. So was the manifest
 * write -- except that the artwork copy went tmp-then-rename and the caption
 * copy did not, so an interrupted caption export left a half-written manifest
 * where the client gate hashes one. That divergence is exactly what a hand copy
 * produces and exactly what one implementation prevents.
 *
 * What each bundle CONTAINS stays separate: `planExport` writes image files and
 * sweeps orphans, `planCaptionExport` writes inline text gated on word count,
 * char count and uniqueness.
 */
import fs from "node:fs"
import path from "node:path"
import { byRecency } from "./lib/row-order.mjs"
import { andScope } from "./lib/export-of.mjs"

/**
 * Newest row per `subject_key|role` wins; the rest are superseded.
 * `roleDefault` fills a blank role -- caption rows default to "hero"; artwork
 * rows always carry a role from the style pack.
 *
 * The order is `byRecency` -- created DESCENDING with id as the final tiebreak
 * (defect C46). Two points about that key:
 *
 *   - It is `created`, not `updated || created`. This exporter writes `status`
 *     onto every row it publishes or supersedes, and each of those writes bumps
 *     `updated`, so ordering on `updated` orders rows by the previous export
 *     rather than by the content.
 *   - Without the id tiebreak two rows back-filled by 012_autodate.js share the
 *     sentinel `created`, every comparison returns 0, and V8's stable sort lets
 *     a stale published row keep the slot -- the original never-republishes
 *     defect, surviving on exactly the rows that had it.
 */
export function pickPublishSet(rows, roleDefault) {
  const list = (rows || []).slice().sort(byRecency)
  const seen = {}
  const publish = []
  const supersede = []
  for (const row of list) {
    const k = String(row.subject_key) + "|" + String(row.role || roleDefault)
    if (!seen[k]) {
      seen[k] = row
      publish.push(row)
    } else {
      supersede.push(row)
    }
  }
  return { publish, supersede }
}

export function nextBundleVersion(existing, todayUtc) {
  const date = todayUtc || new Date().toISOString().slice(0, 10)
  const prefix = date.replace(/-/g, ".")
  const current = existing && existing.bundle_version
  if (current && String(current).startsWith(prefix + ".")) {
    const n = parseInt(String(current).slice(prefix.length + 1), 10)
    return prefix + "." + (Number.isFinite(n) ? n + 1 : 1)
  }
  return prefix + ".1"
}

/**
 * Read one manifest file. A missing, unreadable, or non-object file is
 * `empty`, which the caller chooses: captions want `{entries:{}}`, walks
 * want `{by_port:{}}`.
 */
export function readJsonObject(destPath, empty) {
  try {
    const parsed = JSON.parse(fs.readFileSync(destPath, "utf8"))
    if (parsed && typeof parsed === "object" && !Array.isArray(parsed)) return parsed
    return empty
  } catch (err) {
    return empty
  }
}

/**
 * Write JSON so a reader never sees a partial file: make the directory, write
 * a sibling tmp, then rename. `fsImpl` is the seam the tests record.
 */
async function markExported(col, plan) {
  for (const row of plan.publish) {
    if (row.status === "approved") await col.update(row.id, { status: "published" })
  }
  for (const row of plan.supersede) {
    if (row.status === "approved" || row.status === "published") {
      await col.update(row.id, { status: "superseded" })
    }
  }
}

/**
 * Fetch the two status sets, plan, and on a real run hand the plan to
 * `descriptor.writer` before the status updates. Artwork keeps its own
 * exporter: it converts image bytes and the writer is not a manifest write.
 */
export async function runExport(descriptor, ctx) {
  const d = descriptor
  const c = ctx
  const col = c.pb.collection(d.collection)
  const published = await col.getFullList({
    filter: andScope('status = "published"', c.scope),
  })
  const approved = await col.getFullList({
    filter: andScope('status = "approved"', c.scope),
  })
  const existing = d.readManifest(c.destPath)
  const plan = await d.plan({
    scope: c.scope,
    published,
    approved,
    existingManifest: existing,
    todayUtc: c.todayUtc,
    method: c.method,
  })
  if (plan.ok === false) return plan
  if (!c.dryRun) {
    await d.writer(c.destPath, plan, c)
    await markExported(col, plan)
  }
  return d.summarize(plan, c)
}

export function writeJsonAtomic(destPath, body, fsImpl = fs) {
  const dest = String(destPath)
  const tmp = dest + ".tmp"
  fsImpl.mkdirSync(path.dirname(dest), { recursive: true })
  fsImpl.writeFileSync(tmp, JSON.stringify(body, null, 2) + "\n", "utf8")
  fsImpl.renameSync(tmp, dest)
  return body
}
