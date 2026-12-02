/**
 * PocketBase SDK adapter for pure task_cutover_lib (Brief 04).
 * Shared by seed-escape and cash integration tests.
 */
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { admissibleAuthor } from "./lib/scope-author.mjs"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const cutover = require(join(root, "host/pb_hooks/reminders/task_cutover_lib.js"))
const { noticeToTaskFields } = require(join(root, "host/pb_hooks/reminders/reminders_lib.js"))
const util = require(join(root, "host/pb_hooks/reminders_util.js"))

/**
 * @param {import("pocketbase").default} pb
 * @param {object} notice
 * @param {{ createdBy: string, tripPrimaryScopeId?: string }} opts
 * @returns {Promise<{ wrote: boolean, action: string, record?: object }>}
 */
export async function upsertTaskByPlan(pb, notice, opts) {
  const createdBy = opts.createdBy
  const sanitized = cutover.sanitizeCashOrderNotice(
    notice,
    opts.tripPrimaryScopeId || notice.trip_primary_scope_id
  )
  if (!sanitized || !sanitized.concern_key) {
    return { wrote: false, action: "skip" }
  }

  const existingList = await pb.collection("tasks").getList(1, 1, {
    filter: pb.filter("concern_key = {:k}", { k: sanitized.concern_key }),
  })
  const existingRow = existingList.items[0] || null
  const existingPlain = existingRow
    ? {
        scope_id: util.asId(existingRow.scope),
        state: existingRow.state || "",
      }
    : null

  const plan = cutover.planTaskUpsert(existingPlain, sanitized)
  if (plan.action === "skip") {
    return { wrote: false, action: "skip", record: existingRow || undefined }
  }

  const work = plan.notice
  // The author is admitted against the row's OWN scope, per notice, not taken
  // from the seed identity. A passport prompt lands in the passport's personal
  // scope, which the seed author is usually not a member of, and
  // scope_lib.assertCreateAuthor refuses that create with a 400. Decide it
  // before any I/O: on a cutover the rejection would otherwise arrive after the
  // delete below, losing the task, and upsertNotices has no per-notice catch,
  // so one such notice would abort the entire seed run.
  const author = await admissibleAuthor(
    pb,
    work.scope_id,
    [work.created_by, createdBy],
    { cache: opts.scopeMembersCache, asIdList: util.asIdList }
  )
  if (!author) {
    console.error(
      "task-upsert: no admissible author in scope " +
        work.scope_id +
        " for " +
        sanitized.concern_key +
        "; skipped"
    )
    return { wrote: false, action: "skip_no_author", record: existingRow || undefined }
  }
  const fields = noticeToTaskFields(work)
  const body = {
    scope: work.scope_id,
    created_by: author,
    ...fields,
    trip: work.trip_id || undefined,
  }
  if (!body.traveler) delete body.traveler
  if (!body.document) delete body.document
  if (!body.trip) delete body.trip

  if (plan.action === "delete_then_create" && existingRow) {
    await pb.collection("tasks").delete(existingRow.id)
    const created = await pb.collection("tasks").create(body)
    return { wrote: true, action: "delete_then_create", record: created }
  }

  if (plan.action === "create" || !existingRow) {
    const created = await pb.collection("tasks").create(body)
    return { wrote: true, action: "create", record: created }
  }

  const updated = await pb.collection("tasks").update(existingRow.id, body)
  return { wrote: true, action: "update", record: updated }
}

export { cutover }
