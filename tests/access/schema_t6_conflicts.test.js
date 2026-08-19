/**
 * Template T6 on conflicts: a current-member participant may update.
 * A departed member is refused. Live rules must match RULES.T6.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readdirSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  hasPb,
  authAdmin,
  authUser,
  createUser,
  createScope,
  makeStamp,
  errStatus,
} from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))

const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]

const password = "TestPass-T6-Conflict-2026!"

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function sameRule(live, expected) {
  const closed = (v) => v == null || v === ""
  if (closed(expected)) return closed(live)
  return live === expected
}

function migrationTemplates() {
  const dir = join(root, "pb/pb_migrations")
  const rows = new Map()
  for (const file of readdirSync(dir).sort()) {
    if (!file.endsWith(".js")) continue
    const text = readFileSync(join(dir, file), "utf8")
    const re =
      /^\s*(?:const \w+ = )?define\(app, users, scopes, "([a-z_]+)", "(T\d)"/gm
    let m
    while ((m = re.exec(text))) rows.set(m[1], m[2])
  }
  return rows
}

function asIdList(val) {
  if (!val) return []
  const list = Array.isArray(val) ? val : [val]
  return list
    .map((v) => (v && typeof v === "object" ? v.id : v))
    .filter(Boolean)
    .map(String)
}

describe("conflicts T6 inventory", () => {
  it("define() ships conflicts as T6", () => {
    assert.equal(migrationTemplates().get("conflicts"), "T6")
  })
})

describe("conflicts T6 live schema", { skip: !hasPb }, () => {
  let conflicts

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    conflicts = cols.find((c) => c.name === "conflicts")
  })

  it("exists and its list/view/create/update/delete rules match RULES.T6", () => {
    assert.ok(conflicts, "conflicts collection missing")
    assert.ok(RULES.T6, "RULES.T6 missing")
    for (const key of RULE_KEYS) {
      assert.equal(
        sameRule(conflicts[key], RULES.T6[key]),
        true,
        key +
          " live " +
          JSON.stringify(conflicts[key]) +
          " != " +
          JSON.stringify(RULES.T6[key])
      )
    }
    assert.ok(fieldByName(conflicts, "participants"), "participants missing")
    assert.ok(fieldByName(conflicts, "scope"), "scope missing")
  })
})

describe("conflicts T6 live writes", { skip: !hasPb }, () => {
  let admin
  let owner
  let participant
  let member
  let outsider
  let scope
  let stamp

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
    owner = await createUser(admin, {
      email: `t6-owner-${stamp}@tripplanner.test`,
      password,
      displayName: "T6 Owner",
    })
    participant = await createUser(admin, {
      email: `t6-part-${stamp}@tripplanner.test`,
      password,
      displayName: "T6 Participant",
    })
    member = await createUser(admin, {
      email: `t6-mem-${stamp}@tripplanner.test`,
      password,
      displayName: "T6 Member",
    })
    outsider = await createUser(admin, {
      email: `t6-out-${stamp}@tripplanner.test`,
      password,
      displayName: "T6 Outsider",
    })
    // owners ⊆ editors ⊆ members. Participant and member are members only.
    scope = await createScope(admin, {
      label: `t6-scope-${stamp}`,
      members: [owner.id, participant.id, member.id],
      editors: [owner.id],
      owners: [owner.id],
    })
  })

  async function openConflict(byIds, field) {
    const versions = byIds.map((id, i) => ({
      rev: i + 1,
      value: "v" + (i + 1),
      by: id,
      at: "2026-08-18T00:00:00Z",
    }))
    const row = await admin.collection("conflicts").create({
      scope: scope.id,
      created_by: owner.id,
      entity_ref: `days/${field}-${stamp}`,
      field,
      versions,
    })
    const held = asIdList(row.participants)
    for (const id of byIds) {
      assert.ok(held.includes(id), "participants missing " + id)
    }
    return row
  }

  it("lets a current-member participant update a conflicts row (expected)", async () => {
    const row = await openConflict([participant.id], "place_name")
    const pb = await authUser(participant.email, password)
    const updated = await pb.collection("conflicts").update(row.id, {
      resolution: "keep-participant",
    })
    assert.equal(updated.resolution, "keep-participant")
  })

  it("refuses a departed member (expected)", async () => {
    const live = (await admin.collections.getFullList()).find(
      (c) => c.name === "conflicts"
    )
    assert.ok(RULES.T6, "RULES.T6 missing")
    assert.equal(sameRule(live.updateRule, RULES.T6.updateRule), true)
    assert.match(String(live.updateRule || ""), /scope\.members\.id \?=/)
    assert.match(String(live.updateRule || ""), /participants\.id \?=/)

    const departed = await createUser(admin, {
      email: `t6-left-${stamp}@tripplanner.test`,
      password,
      displayName: "T6 Departed",
    })
    await admin.collection("scopes").update(scope.id, {
      members: [owner.id, participant.id, member.id, departed.id],
      editors: [owner.id],
      owners: [owner.id],
    })
    const row = await openConflict([departed.id], "notes")
    await admin.collection("scopes").update(scope.id, {
      members: [owner.id, participant.id, member.id],
      editors: [owner.id],
      owners: [owner.id],
    })
    const pb = await authUser(departed.email, password)
    await assert.rejects(
      () => pb.collection("conflicts").update(row.id, { resolution: "stale" }),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 404 || s === 403, "update expected 403/404, got " + s)
        return true
      }
    )
    await assert.rejects(
      () => pb.collection("conflicts").getOne(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 404 || s === 403, "view expected 403/404, got " + s)
        return true
      }
    )
  })

  it("refuses an outsider (error)", async () => {
    const row = await openConflict([participant.id], "label")
    const pb = await authUser(outsider.email, password)
    await assert.rejects(
      () => pb.collection("conflicts").getOne(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 404 || s === 403, "view expected 403/404, got " + s)
        return true
      }
    )
    await assert.rejects(
      () => pb.collection("conflicts").update(row.id, { resolution: "nope" }),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 404 || s === 403, "update expected 403/404, got " + s)
        return true
      }
    )
  })

  it("lets a current-member owner update even when not a participant (expected)", async () => {
    const row = await openConflict([participant.id], "kind")
    assert.equal(asIdList(row.participants).includes(owner.id), false)
    const pb = await authUser(owner.email, password)
    const updated = await pb.collection("conflicts").update(row.id, {
      resolution: "owner-decide",
    })
    assert.equal(updated.resolution, "owner-decide")
  })

  it("hides the row from a current member who is not a participant or owner (edge)", async () => {
    const row = await openConflict([participant.id], "hidden")
    const pb = await authUser(member.email, password)
    await assert.rejects(
      () => pb.collection("conflicts").getOne(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 404 || s === 403, "view expected 403/404, got " + s)
        return true
      }
    )
  })

  it("refuses a client create and a client delete (error)", async () => {
    const pb = await authUser(owner.email, password)
    await assert.rejects(
      () =>
        pb.collection("conflicts").create({
          scope: scope.id,
          entity_ref: `days/create-${stamp}`,
          field: "place_name",
          versions: [{ rev: 1, value: "x", by: owner.id }],
        }),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 403 || s === 404, "create expected 403/404, got " + s)
        return true
      }
    )
    const row = await openConflict([participant.id], "keep")
    await assert.rejects(
      () => pb.collection("conflicts").delete(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 403 || s === 404, "delete expected 403/404, got " + s)
        return true
      }
    )
  })
})
