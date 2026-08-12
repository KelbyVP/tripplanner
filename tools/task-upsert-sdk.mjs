/**
 * PocketBase SDK adapter for pure task_cutover_lib (Brief 04).
 * Shared by seed-escape and cash integration tests.
 */
import { createRequire } from "node:module"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "..")
const cutover = require(join(root, "pb/pb_hooks/task_cutover_lib.js"))
const { noticeToTaskFields } = require(join(root, "pb/pb_hooks/reminders_lib.js"))
const util = require(join(root, "pb/pb_hooks/reminders_util.js"))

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
  const fields = noticeToTaskFields(work)
  const body = {
    scope: work.scope_id,
    created_by: createdBy,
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
