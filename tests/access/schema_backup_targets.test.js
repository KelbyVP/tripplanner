/**
 * backup_targets is T3 owner-only. A partner who does not own
 * the scope cannot read the backup credential. No destination_path.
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
  client as makeClient,
} from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))

const password = "TestPass-BackupTargets-2026!"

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

describe("backup_targets migration inventory", () => {
  it("define() ships backup_targets as T3", () => {
    assert.equal(migrationTemplates().get("backup_targets"), "T3")
  })

  it("is absent from PARENT_OF, ARTWORK_OF, and CAPTION_OF", () => {
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "backup_targets"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.ARTWORK_OF, "backup_targets"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.CAPTION_OF, "backup_targets"),
      false
    )
  })
})

describe("backup_targets live schema", { skip: !hasPb }, () => {
  let backupTargets

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    backupTargets = cols.find((c) => c.name === "backup_targets")
  })

  it("exists and create/update/delete match RULES.T3", () => {
    assert.ok(backupTargets, "backup_targets collection missing")
    assert.ok(RULES.T3, "RULES.T3 missing")
    for (const key of ["createRule", "updateRule", "deleteRule"]) {
      assert.equal(
        sameRule(backupTargets[key], RULES.T3[key]),
        true,
        key +
          " live " +
          JSON.stringify(backupTargets[key]) +
          " != " +
          JSON.stringify(RULES.T3[key])
      )
    }
    assert.ok(fieldByName(backupTargets, "scope"), "scope missing")
    assert.ok(fieldByName(backupTargets, "created_by"), "created_by missing")
    // Stock T3 list/view is member-read. token_ref must stay owner-only.
    assert.equal(sameRule(backupTargets.listRule, RULES.T3.createRule), true)
    assert.equal(sameRule(backupTargets.viewRule, RULES.T3.createRule), true)
  })

  it("carries provider, account_id, folder_id, and token_ref, and no destination_path", () => {
    assert.ok(backupTargets, "backup_targets collection missing")
    for (const name of ["provider", "account_id", "folder_id", "token_ref"]) {
      const field = fieldByName(backupTargets, name)
      assert.ok(field, name + " missing")
    }
    assert.equal(fieldByName(backupTargets, "destination_path"), null)
    const keyRef = fieldByName(backupTargets, "key_ref")
    assert.ok(keyRef, "key_ref missing")
  })
})

describe("backup_targets live reads", { skip: !hasPb }, () => {
  let admin
  let owner
  let member
  let outsider
  let scope
  let row
  let stamp

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
    owner = await createUser(admin, {
      email: `bt-owner-${stamp}@tripplanner.test`,
      password,
      displayName: "Backup Owner",
    })
    member = await createUser(admin, {
      email: `bt-mem-${stamp}@tripplanner.test`,
      password,
      displayName: "Backup Member",
    })
    outsider = await createUser(admin, {
      email: `bt-out-${stamp}@tripplanner.test`,
      password,
      displayName: "Backup Outsider",
    })
    // owners ⊆ editors ⊆ members. Member is a member only.
    scope = await createScope(admin, {
      label: `bt-scope-${stamp}`,
      members: [owner.id, member.id],
      editors: [owner.id],
      owners: [owner.id],
    })
    row = await admin.collection("backup_targets").create({
      scope: scope.id,
      created_by: owner.id,
      provider: "google_drive",
      account_id: "owner@gmail.com",
      folder_id: "folder-" + stamp,
      token_ref: "token-" + stamp,
      key_ref: "key-" + stamp,
    })
  })

  it("is readable by its scope's owners and by nobody else (expected)", async () => {
    const pb = await authUser(owner.email, password)
    const viewed = await pb.collection("backup_targets").getOne(row.id)
    assert.equal(viewed.id, row.id)
    assert.equal(viewed.provider, "google_drive")
    assert.equal(viewed.token_ref, "token-" + stamp)

    const listed = await pb.collection("backup_targets").getFullList()
    assert.ok(
      listed.some((r) => r.id === row.id),
      "owner must list the backup_targets row"
    )

    const foreign = await authUser(outsider.email, password)
    await assert.rejects(
      () => foreign.collection("backup_targets").getOne(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 404 || s === 403, "outsider view expected 403/404, got " + s)
        return true
      }
    )
  })

  it("refuses a second member of the same scope who does not own it (expected)", async () => {
    const pb = await authUser(member.email, password)
    await assert.rejects(
      () => pb.collection("backup_targets").getOne(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(s === 404 || s === 403, "member view expected 403/404, got " + s)
        return true
      }
    )
    const listed = await pb.collection("backup_targets").getFullList()
    assert.equal(
      listed.some((r) => r.id === row.id),
      false,
      "non-owner member must not list the backup_targets row"
    )
  })

  it("refuses an outsider list and an anonymous view (error)", async () => {
    const pb = await authUser(outsider.email, password)
    const listed = await pb.collection("backup_targets").getFullList()
    assert.equal(
      listed.some((r) => r.id === row.id),
      false,
      "outsider must not list the backup_targets row"
    )

    const anon = makeClient()
    await assert.rejects(
      () => anon.collection("backup_targets").getOne(row.id),
      (err) => {
        const s = errStatus(err)
        assert.ok(
          s === 401 || s === 403 || s === 404,
          "anon view expected 401/403/404, got " + s
        )
        return true
      }
    )
  })
})
