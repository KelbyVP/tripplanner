/**
 * Live schema: every define() collection rule matches RULES string
 * for string. devices is T7 and keys on user.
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

const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]

const SPINE = new Set(["users", "scopes"])

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function liveBaseCollections(cols) {
  return cols.filter((c) => c.type !== "view" && !c.name.startsWith("_"))
}

/** Live unset is null. A closed template is null. Some APIs emit "". */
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
  rows.set("devices", "T7")
  return rows
}

describe("sameRule closed-rule match", () => {
  it("treats null and empty as the same closed rule", () => {
    assert.equal(sameRule(null, null), true)
    assert.equal(sameRule("", null), true)
    assert.equal(sameRule(null, ""), true)
    assert.equal(sameRule("", ""), true)
    assert.equal(sameRule("x", "x"), true)
    assert.equal(sameRule("x", "y"), false)
    assert.equal(sameRule("x", null), false)
    assert.equal(sameRule(null, "x"), false)
  })
})

describe("schema live rules", { skip: !hasPb }, () => {
  let live

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    live = liveBaseCollections(cols)
  })

  it("every live rule matches RULES string for string", () => {
    const templates = migrationTemplates()
    const mismatches = []
    const unknown = []
    for (const col of live) {
      const template = templates.get(col.name)
      if (!template) {
        if (!SPINE.has(col.name)) unknown.push(col.name)
        continue
      }
      const want = RULES[template]
      if (!want) {
        mismatches.push(col.name + " missing RULES." + template)
        continue
      }
      for (const key of RULE_KEYS) {
        let expected = want[key]
        // token_ref is a credential. Stock T3 list/view is member-read.
        if (
          col.name === "backup_targets" &&
          (key === "listRule" || key === "viewRule")
        ) {
          expected = RULES.T3.createRule
        }
        if (!sameRule(col[key], expected)) {
          mismatches.push(
            col.name +
              "." +
              key +
              " live " +
              JSON.stringify(col[key]) +
              " != " +
              JSON.stringify(expected)
          )
        }
      }
    }
    assert.deepEqual(unknown, [])
    assert.deepEqual(mismatches, [])
  })

  it("devices is template T7 and keys on user", () => {
    const devices = live.find((c) => c.name === "devices")
    assert.ok(devices, "devices collection missing")
    const own = '@request.auth.id != "" && user = @request.auth.id'
    assert.equal(sameRule(devices.listRule, own), true, "listRule")
    assert.equal(sameRule(devices.viewRule, own), true, "viewRule")
    assert.equal(sameRule(devices.updateRule, own), true, "updateRule")
    assert.equal(sameRule(devices.deleteRule, own), true, "deleteRule")
    assert.equal(sameRule(devices.createRule, null), true, "createRule")

    const userField = fieldByName(devices, "user")
    assert.ok(userField, "devices.user missing")
    assert.equal(userField.type, "relation")
    assert.ok(fieldByName(devices, "scope"), "devices stays scoped")

    assert.match(String(devices.listRule || ""), /user = @request\.auth\.id/)
    assert.equal(
      /created_by = @request\.auth\.id/.test(String(devices.listRule || "")),
      false
    )
    assert.equal(migrationTemplates().get("devices"), "T7")
    assert.equal(RULES.T7.listRule, own)
    assert.equal(RULES.T7.createRule, null)
  })
})
