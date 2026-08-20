/**
 * Live occasions display columns (Brief 11): optional eyebrow / detail.
 * Named in tools/verify.ps1. Uses the gate temp PocketBase (TP_URL).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  hasPb,
  authAdmin,
  authUser,
  bootstrap,
  createUser,
  createScope,
  createDay,
  makeStamp,
  errStatus,
} from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))

const CONTRACT = readFileSync(
  join(root, "docs/access-control-contract.md"),
  "utf8"
)

const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]

const PASSWORD = "TestPass-OccasionDisplay-2026!"

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function textMax(field) {
  if (field == null) return null
  if (typeof field.max === "number") return field.max
  if (field.options && typeof field.options.max === "number") {
    return field.options.max
  }
  return null
}

function sameRule(live, expected) {
  const closed = (v) => v == null || v === ""
  if (closed(expected)) return closed(live)
  return live === expected
}

function contractCollectionNames() {
  const section = CONTRACT.split("## 5. Collection inventory")[1] || ""
  const until = section.split("## 6.")[0] || section
  const names = new Set()
  const re = /^\|\s*`([a-z_]+)`\s*\|/gm
  let m
  while ((m = re.exec(until))) names.add(m[1])
  return names
}

describe("occasions display fields", { skip: !hasPb }, () => {
  let admin
  let occasionsCol
  let liveCols

  before(async () => {
    admin = await authAdmin()
    liveCols = await admin.collections.getFullList()
    occasionsCol = liveCols.find((c) => c.name === "occasions")
  })

  it("schema has optional eyebrow max 80 and detail max 500", () => {
    assert.ok(occasionsCol, "occasions collection missing")
    const eyebrow = fieldByName(occasionsCol, "eyebrow")
    assert.ok(eyebrow, "eyebrow missing on occasions")
    assert.equal(eyebrow.type, "text")
    assert.equal(!!eyebrow.required, false)
    assert.equal(textMax(eyebrow), 80)

    const detail = fieldByName(occasionsCol, "detail")
    assert.ok(detail, "detail missing on occasions")
    assert.equal(detail.type, "text")
    assert.equal(!!detail.required, false)
    assert.equal(textMax(detail), 500)
  })

  it("collection count is unchanged", () => {
    const live = liveCols.filter(
      (c) => c.type !== "view" && !c.name.startsWith("_")
    )
    const contract = contractCollectionNames()
    assert.equal(live.length, contract.size)
    assert.equal(
      live.some((c) => c.name === "occasions"),
      true
    )
  })

  it("T1 list/view member, write editor rules are unchanged", () => {
    assert.ok(occasionsCol, "occasions collection missing")
    assert.ok(RULES.T1, "RULES.T1 missing")
    for (const key of RULE_KEYS) {
      assert.equal(
        sameRule(occasionsCol[key], RULES.T1[key]),
        true,
        key +
          " live " +
          JSON.stringify(occasionsCol[key]) +
          " != " +
          JSON.stringify(RULES.T1[key])
      )
    }
  })

  it("curator PATCH then member list round-trips eyebrow and detail", async () => {
    const ctx = await bootstrap({
      prefix: "occ-disp",
      users: ["ed", "mem"],
      editors: ["ed"],
      owners: ["ed"],
      trip: true,
      sessions: true,
      password: PASSWORD,
    })
    const day = await createDay(ctx.admin, {
      scope: ctx.scope.id,
      trip: ctx.trip.id,
      created_by: ctx.users.ed.id,
      date: "2026-09-28",
      kind: "port",
      segment_time_offset_min: -180,
    })
    const editor = ctx.sessions.ed
    const created = await editor.collection("occasions").create({
      scope: ctx.scope.id,
      day: day.id,
      created_by: ctx.users.ed.id,
      kind: "transit",
      label: "Return to ship",
      start: "15:00",
      end: "16:30",
      dress_code: "casual",
    })
    const patched = await ctx.admin.collection("occasions").update(created.id, {
      eyebrow: "Don't miss the boat",
      detail: "Garden Cafe is on deck 8.",
    })
    assert.equal(patched.eyebrow, "Don't miss the boat")
    assert.equal(patched.detail, "Garden Cafe is on deck 8.")

    const member = ctx.sessions.mem
    const listed = await member.collection("occasions").getFullList()
    const hit = listed.find((row) => row.id === created.id)
    assert.ok(hit, "member must list the curator-written row")
    assert.equal(hit.eyebrow, "Don't miss the boat")
    assert.equal(hit.detail, "Garden Cafe is on deck 8.")
  })

  it("other-scope user cannot list Scope A occasions", async () => {
    const stamp = makeStamp()
    const owner = await createUser(admin, {
      email: `occ-disp-a-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Occ A",
    })
    const outsider = await createUser(admin, {
      email: `occ-disp-b-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Occ B",
    })
    const scopeA = await createScope(admin, {
      label: `occ-disp-a-${stamp}`,
      members: [owner.id],
      editors: [owner.id],
      owners: [owner.id],
    })
    const scopeB = await createScope(admin, {
      label: `occ-disp-b-${stamp}`,
      members: [outsider.id],
      editors: [outsider.id],
      owners: [outsider.id],
    })
    const tripA = await admin.collection("trips").create({
      scope: scopeA.id,
      created_by: owner.id,
      type: "cruise",
      name: `occ-disp-a-${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    await admin.collection("trips").create({
      scope: scopeB.id,
      created_by: outsider.id,
      type: "cruise",
      name: `occ-disp-b-${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    const day = await createDay(admin, {
      scope: scopeA.id,
      trip: tripA.id,
      created_by: owner.id,
      date: "2026-09-28",
      kind: "port",
      segment_time_offset_min: -180,
    })
    const occ = await admin.collection("occasions").create({
      scope: scopeA.id,
      day: day.id,
      created_by: owner.id,
      kind: "transit",
      label: "Return to ship",
      start: "15:00",
    })
    const other = await authUser(outsider.email, PASSWORD)
    let rows = []
    try {
      rows = await other.collection("occasions").getFullList()
    } catch (err) {
      const status = errStatus(err)
      assert.ok(status === 403 || status === 404, "status " + status)
      rows = []
    }
    assert.equal(
      rows.some((row) => row.id === occ.id),
      false,
      "other-scope user listed Scope A occasion"
    )
  })

  it("create without eyebrow and detail stores empty strings, not 400", async () => {
    const ctx = await bootstrap({
      prefix: "occ-empty",
      users: ["ed"],
      editors: ["ed"],
      owners: ["ed"],
      trip: true,
      sessions: true,
      password: PASSWORD,
    })
    const day = await createDay(ctx.admin, {
      scope: ctx.scope.id,
      trip: ctx.trip.id,
      created_by: ctx.users.ed.id,
      date: "2026-09-29",
      kind: "sea",
      segment_time_offset_min: 0,
    })
    const created = await ctx.sessions.ed.collection("occasions").create({
      scope: ctx.scope.id,
      day: day.id,
      created_by: ctx.users.ed.id,
      kind: "pool",
      label: "Pool / open deck",
      start: "10:00",
    })
    assert.ok(created.id)
    assert.equal(created.eyebrow || "", "")
    assert.equal(created.detail || "", "")
  })
})
