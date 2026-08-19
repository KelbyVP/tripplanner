/**
 * notice_log.task is optional. A row may name a conflict and a subject_ref.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import {
  hasPb,
  authAdmin,
  authUser,
  createUser,
  createScope,
  makeStamp,
} from "../support/harness.js"

const password = "TestPass-NoticeLog-2026!"

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function relationId(value) {
  if (value == null || value === "") return null
  if (typeof value === "string") return value
  return value.id || null
}

describe("notice_log live schema", { skip: !hasPb }, () => {
  let noticeLog
  let conflicts

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    noticeLog = cols.find((c) => c.name === "notice_log")
    conflicts = cols.find((c) => c.name === "conflicts")
  })

  it("task is optional and conflict plus subject_ref exist (expected)", () => {
    assert.ok(noticeLog, "notice_log collection missing")
    const task = fieldByName(noticeLog, "task")
    assert.ok(task, "task missing")
    assert.equal(task.type, "relation")
    assert.equal(!!task.required, false)

    const conflict = fieldByName(noticeLog, "conflict")
    assert.ok(conflict, "conflict missing")
    assert.equal(conflict.type, "relation")
    assert.equal(!!conflict.required, false)
    assert.equal(!!conflict.cascadeDelete, false)
    assert.ok(conflicts, "conflicts collection missing")
    assert.equal(conflict.collectionId, conflicts.id)

    const subject = fieldByName(noticeLog, "subject_ref")
    assert.ok(subject, "subject_ref missing")
    assert.equal(subject.type, "text")
    assert.equal(!!subject.required, false)
  })
})

describe("notice_log live writes", { skip: !hasPb }, () => {
  let admin
  let user
  let scope
  let stamp
  let taskId
  let conflictId

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
    user = await createUser(admin, {
      email: `nlog-${stamp}@tripplanner.test`,
      password,
      displayName: "Notice Log",
    })
    scope = await createScope(admin, {
      label: `nlog-scope-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
    const task = await admin.collection("tasks").create({
      scope: scope.id,
      created_by: user.id,
      title: `nlog-task-${stamp}`,
      state: "open",
    })
    taskId = task.id
    const conflict = await admin.collection("conflicts").create({
      scope: scope.id,
      created_by: user.id,
      entity_ref: `days/nlog-${stamp}`,
      field: "place_name",
      versions: [{ rev: 1, value: "Motril", by: user.id }],
    })
    conflictId = conflict.id
  })

  it("accepts a row with no task (expected)", async () => {
    const pb = await authUser(user.email, password)
    const row = await pb.collection("notice_log").create({
      scope: scope.id,
      outcome: "sent",
      detail: "conflict notice",
    })
    assert.equal(relationId(row.task), null)
    assert.equal(row.outcome, "sent")
  })

  it("still accepts a row that names a task (expected)", async () => {
    const pb = await authUser(user.email, password)
    const row = await pb.collection("notice_log").create({
      scope: scope.id,
      task: taskId,
      outcome: "failed",
      detail: "task notice",
    })
    assert.equal(relationId(row.task), taskId)
    assert.equal(row.outcome, "failed")
  })

  it("stores conflict and subject_ref (edge)", async () => {
    const pb = await authUser(user.email, password)
    const row = await pb.collection("notice_log").create({
      scope: scope.id,
      outcome: "dry_run",
      conflict: conflictId,
      subject_ref: `days/nlog-${stamp}`,
    })
    assert.equal(relationId(row.conflict), conflictId)
    assert.equal(row.subject_ref, `days/nlog-${stamp}`)
    assert.equal(relationId(row.task), null)
  })
})
