/**
 * A tool may not stamp a task's author from a fixed seed identity.
 *
 * scope_lib.assertCreateAuthor (Phase 1, model create hook) admits the AUTHOR,
 * not just the row: created_by must name a member of the scope the row lands
 * in. An entry-rule prompt for a passport is deliberately scoped to the
 * PASSPORT's scope (entry_rules_lib.js resolveScopeId), which is usually a
 * personal scope - Scope E, members: Jill - while every seed tool passes
 * createdBy = trip.created_by (Kelby). Kelby is a member of the TRIP scope,
 * which is not the scope that task lands in, so the create is refused 400 and
 * upsertNotices has no per-notice catch: the first such task aborts the whole
 * seed run.
 *
 * The author is therefore resolved against the row's own scope, per notice.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { upsertTaskByPlan } from "../../tools/task-upsert-sdk.mjs"
import { pickAdmissibleAuthor } from "../../tools/lib/scope-author.mjs"

function makePb({ scopes = {}, existing = null } = {}) {
  const calls = { create: [], update: [], delete: [], getOne: [] }
  return {
    calls,
    filter(expr, params) {
      return expr + " " + JSON.stringify(params)
    },
    collection(name) {
      return {
        async getList() {
          return { items: existing ? [existing] : [] }
        },
        async getOne(id) {
          calls.getOne.push({ name, id })
          const row = scopes[id]
          if (!row) throw new Error(name + " missing " + id)
          return row
        },
        async create(row) {
          calls.create.push({ name, row })
          return { id: "t_new", ...row }
        },
        async update(id, data) {
          calls.update.push({ name, id, data })
          return { id, ...data }
        },
        async delete(id) {
          calls.delete.push({ name, id })
        },
      }
    },
  }
}

function passportNotice(extra) {
  return {
    concern_key: "entry:passport:jill",
    scope_id: "s_jill",
    title: "Passport expires before entry",
    kind: "document_watch",
    fire_date: "2026-09-01",
    ...(extra || {}),
  }
}

describe("pickAdmissibleAuthor", () => {
  it("returns the first candidate that is a member (expected)", () => {
    assert.equal(
      pickAdmissibleAuthor(["u_kelby", "u_jill"], ["u_jill", "u_ann"]),
      "u_jill"
    )
    assert.equal(pickAdmissibleAuthor(["u_ann"], ["u_jill", "u_ann"]), "u_ann")
  })

  it("falls back to the first member when no candidate is admissible (edge)", () => {
    assert.equal(pickAdmissibleAuthor(["u_kelby"], ["u_jill"]), "u_jill")
    assert.equal(pickAdmissibleAuthor([], ["u_jill"]), "u_jill")
    assert.equal(pickAdmissibleAuthor([null, ""], ["u_jill"]), "u_jill")
  })

  it("returns empty when the scope has no members (error)", () => {
    assert.equal(pickAdmissibleAuthor(["u_kelby"], []), "")
    assert.equal(pickAdmissibleAuthor(null, null), "")
  })
})

describe("upsertTaskByPlan author admission", () => {
  it("stamps a member of the task's own scope, not the seed author (expected)", async () => {
    const pb = makePb({ scopes: { s_jill: { id: "s_jill", members: ["u_jill"] } } })
    const result = await upsertTaskByPlan(pb, passportNotice(), {
      createdBy: "u_kelby",
      tripPrimaryScopeId: "s_trip",
    })
    assert.equal(result.action, "create")
    assert.equal(pb.calls.create.length, 1)
    assert.equal(pb.calls.create[0].row.scope, "s_jill")
    assert.equal(pb.calls.create[0].row.created_by, "u_jill")
  })

  it("keeps the seed author when the seed author is a member (expected)", async () => {
    const pb = makePb({
      scopes: { s_trip: { id: "s_trip", members: ["u_kelby", "u_jill"] } },
    })
    await upsertTaskByPlan(pb, passportNotice({ scope_id: "s_trip" }), {
      createdBy: "u_kelby",
      tripPrimaryScopeId: "s_trip",
    })
    assert.equal(pb.calls.create[0].row.created_by, "u_kelby")
  })

  it("skips before any write when the scope admits no author (error)", async () => {
    const pb = makePb({
      scopes: { s_jill: { id: "s_jill", members: [] } },
      existing: { id: "t_old", scope: "s_other", state: "due" },
    })
    const result = await upsertTaskByPlan(pb, passportNotice(), {
      createdBy: "u_kelby",
      tripPrimaryScopeId: "s_trip",
    })
    assert.equal(result.wrote, false)
    assert.equal(result.action, "skip_no_author")
    // The cutover deletes before it re-creates. A rejection at create would
    // land after that delete and lose the task, so the decision comes first.
    assert.deepEqual(pb.calls.delete, [])
    assert.deepEqual(pb.calls.create, [])
  })

  it("skips when the scope row cannot be read rather than stamping the seed author (error)", async () => {
    const pb = makePb({ scopes: {} })
    const result = await upsertTaskByPlan(pb, passportNotice(), {
      createdBy: "u_kelby",
      tripPrimaryScopeId: "s_trip",
    })
    assert.equal(result.action, "skip_no_author")
    assert.deepEqual(pb.calls.create, [])
  })

  it("reads each scope once across notices when a cache is passed (edge)", async () => {
    const pb = makePb({ scopes: { s_jill: { id: "s_jill", members: ["u_jill"] } } })
    const cache = new Map()
    for (const key of ["a", "b"]) {
      await upsertTaskByPlan(pb, passportNotice({ concern_key: "entry:" + key }), {
        createdBy: "u_kelby",
        tripPrimaryScopeId: "s_trip",
        scopeMembersCache: cache,
      })
    }
    assert.equal(pb.calls.getOne.filter((c) => c.name === "scopes").length, 1)
    assert.equal(pb.calls.create.length, 2)
  })
})
