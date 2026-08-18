/**
 * An invite code has no expiry, so the collection must not carry expires.
 * Section 5 still lists the shipped schema only, so this file asserts T5 itself.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readdirSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { hasPb, authAdmin } from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))

const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]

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

describe("invites migration inventory", () => {
  it("define() ships invites as T5", () => {
    assert.equal(migrationTemplates().get("invites"), "T5")
  })

  it("is absent from PARENT_OF, ARTWORK_OF, and CAPTION_OF", () => {
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "invites"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.ARTWORK_OF, "invites"),
      false
    )
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog.CAPTION_OF, "invites"),
      false
    )
  })

  it("pb/ has no join_codes collection or hook", () => {
    const pbRoot = join(root, "pb")
    const hits = []
    function walk(dir) {
      for (const name of readdirSync(dir, { withFileTypes: true })) {
        const full = join(dir, name.name)
        if (name.isDirectory()) {
          if (name.name === "pb_data" || name.name === "node_modules") continue
          walk(full)
          continue
        }
        if (!/\.(js|mjs|json)$/.test(name.name)) continue
        const text = readFileSync(full, "utf8")
        if (/join_codes?/.test(text)) hits.push(full)
      }
    }
    walk(pbRoot)
    assert.deepEqual(hits, [])
  })
})

describe("invites live schema", { skip: !hasPb }, () => {
  let invites

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    const live = cols.filter((c) => c.type !== "view" && !c.name.startsWith("_"))
    invites = live.find((c) => c.name === "invites")
  })

  it("exists and its list/view/create/update/delete rules match RULES.T5", () => {
    assert.ok(invites, "invites collection missing")
    for (const key of RULE_KEYS) {
      assert.equal(
        sameRule(invites[key], RULES.T5[key]),
        true,
        key +
          " live " +
          JSON.stringify(invites[key]) +
          " != " +
          JSON.stringify(RULES.T5[key])
      )
    }
  })

  it("carries no expires field", () => {
    assert.ok(invites, "invites collection missing")
    assert.equal(fieldByName(invites, "expires"), null)
  })

  it("is unscoped: no scope, rev, or contested_fields; created/updated stay", () => {
    assert.ok(invites, "invites collection missing")
    assert.equal(fieldByName(invites, "scope"), null)
    assert.equal(fieldByName(invites, "rev"), null)
    assert.equal(fieldByName(invites, "contested_fields"), null)
    const created = fieldByName(invites, "created")
    const updated = fieldByName(invites, "updated")
    assert.ok(created, "created missing")
    assert.ok(updated, "updated missing")
    assert.equal(created.type, "autodate")
    assert.equal(updated.type, "autodate")
  })

  it("carries code, user, home_scope, granted_scopes, redeemed, created_by", () => {
    assert.ok(invites, "invites collection missing")
    const code = fieldByName(invites, "code")
    assert.ok(code, "code missing")
    assert.equal(code.type, "text")

    for (const name of ["user", "home_scope", "created_by"]) {
      const field = fieldByName(invites, name)
      assert.ok(field, name + " missing")
      assert.equal(field.type, "relation")
      assert.equal(!!field.required, true)
      assert.equal(!!field.cascadeDelete, false)
    }

    const granted = fieldByName(invites, "granted_scopes")
    assert.ok(granted, "granted_scopes missing")
    assert.equal(granted.type, "relation")
    assert.ok(granted.maxSelect > 1, "granted_scopes must be many")
    assert.equal(!!granted.cascadeDelete, false)

    const redeemed = fieldByName(invites, "redeemed")
    assert.ok(redeemed, "redeemed missing")
    assert.equal(redeemed.type, "date")
    assert.equal(!!redeemed.required, false)
  })
})
