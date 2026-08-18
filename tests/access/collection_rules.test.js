/**
 * Shared RULES + define helper. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync, readdirSync } from "node:fs"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const {
  AUTH,
  SM,
  SE,
  SO,
  BY,
  RULES,
  rel,
  define,
} = require(join(root, "pb/pb_hooks/collection_rules.js"))

const contractPath = join(root, "docs/access-control-contract.md")
const contractText = readFileSync(contractPath, "utf8")

/**
 * Contract §5 rows, as collection name to template.
 * The §5 region runs from the section heading to the "## 6." heading, which is the
 * same region isolation.test.js reads for assertion 1.
 */
function contractInventory() {
  const section = contractText.split("## 5. Collection inventory")[1] || ""
  const until = section.split("## 6.")[0] || section
  const rows = new Map()
  const re = /^\|\s*`([a-z_]+)`\s*\|\s*([^|]+?)\s*\|/gm
  let m
  while ((m = re.exec(until))) rows.set(m[1], m[2])
  rows.delete("users")
  return rows
}

function assertAutodatePair(fields, start) {
  const created = fields[start]
  const updated = fields[start + 1]
  assert.equal(created.name, "created")
  assert.equal(created.type, "autodate")
  assert.equal(created.onCreate, true)
  assert.equal(created.onUpdate, false)
  assert.equal(updated.name, "updated")
  assert.equal(updated.type, "autodate")
  assert.equal(updated.onCreate, true)
  assert.equal(updated.onUpdate, true)
}

/** Collection name to template, read from every define() call in pb/pb_migrations. */
function migrationInventory() {
  const dir = join(root, "pb/pb_migrations")
  const rows = new Map()
  for (const file of readdirSync(dir).sort()) {
    if (!file.endsWith(".js")) continue
    const text = readFileSync(join(dir, file), "utf8")
    const re = /^\s*(?:const \w+ = )?define\(app, users, scopes, "([a-z_]+)", "(T\d)"/gm
    let m
    while ((m = re.exec(text))) rows.set(m[1], m[2])
  }
  // 001_access_spine.js writes scopes by hand; §5.1 publishes its rules.
  rows.set("scopes", "special")
  return rows
}

describe("collection_rules RULES", () => {
  it("T1 list/view/create match the PB 0.39 contract strings", () => {
    assert.equal(AUTH, '@request.auth.id != ""')
    assert.equal(SM, "scope.members.id ?= @request.auth.id")
    assert.equal(SE, "scope.editors.id ?= @request.auth.id")
    assert.equal(SO, "scope.owners.id ?= @request.auth.id")
    assert.equal(BY, "created_by = @request.auth.id")
    assert.equal(RULES.T1.listRule, AUTH + " && " + SM)
    assert.equal(RULES.T1.viewRule, AUTH + " && " + SM)
    assert.equal(RULES.T1.createRule, AUTH + " && " + SE)
    assert.equal(RULES.T1.updateRule, AUTH + " && " + SE)
    assert.equal(RULES.T1.deleteRule, AUTH + " && " + SE)
  })

  it("contract §4 publishes the live .id ?= T1 strings", () => {
    assert.match(contractText, /scope\.members\.id \?= @request\.auth\.id/)
    assert.match(contractText, /scope\.editors\.id \?= @request\.auth\.id/)
    assert.match(contractText, /scope\.owners\.id \?= @request\.auth\.id/)
    assert.equal(contractText.includes(RULES.T1.listRule), true)
    assert.equal(contractText.includes(RULES.T1.createRule), true)
    assert.match(
      contractText,
      /older prose form matches nothing|matches zero rows/
    )
  })

  it("T2–T5 templates exist and T5 is locked (null)", () => {
    assert.equal(RULES.T2.listRule, AUTH + " && " + SM)
    assert.equal(RULES.T2.viewRule, AUTH + " && " + SM)
    assert.equal(RULES.T2.createRule, AUTH + " && " + SM)
    assert.equal(RULES.T2.updateRule, AUTH + " && " + SM + " && " + BY)
    assert.equal(RULES.T2.deleteRule, AUTH + " && " + SM + " && " + BY)

    assert.equal(RULES.T3.listRule, AUTH + " && " + SM)
    assert.equal(RULES.T3.viewRule, AUTH + " && " + SM)
    assert.equal(RULES.T3.createRule, AUTH + " && " + SO)
    assert.equal(RULES.T3.updateRule, AUTH + " && " + SO)
    assert.equal(RULES.T3.deleteRule, AUTH + " && " + SO)

    assert.equal(RULES.T4.listRule, AUTH + " && " + BY)
    assert.equal(RULES.T4.viewRule, AUTH + " && " + BY)
    assert.equal(RULES.T4.createRule, AUTH + " && " + SM)
    assert.equal(RULES.T4.updateRule, AUTH + " && " + BY)
    assert.equal(RULES.T4.deleteRule, AUTH + " && " + BY)

    assert.equal(RULES.T5.listRule, null)
    assert.equal(RULES.T5.viewRule, null)
    assert.equal(RULES.T5.createRule, null)
    assert.equal(RULES.T5.updateRule, null)
    assert.equal(RULES.T5.deleteRule, null)
  })

  it("T6 keys list/view/update on current-member participants or owners and locks create/delete", () => {
    const access =
      AUTH +
      " && " +
      SM +
      " && ( participants.id ?= @request.auth.id || " +
      SO +
      " )"
    assert.equal(RULES.T6.listRule, access)
    assert.equal(RULES.T6.viewRule, access)
    assert.equal(RULES.T6.updateRule, access)
    assert.equal(RULES.T6.createRule, null)
    assert.equal(RULES.T6.deleteRule, null)
    assert.match(RULES.T6.listRule, /scope\.members\.id \?= @request\.auth\.id/)
    assert.match(RULES.T6.listRule, /participants\.id \?= @request\.auth\.id/)
  })

  it("T7 keys list/view/update/delete on user and locks create", () => {
    const own = AUTH + " && user = @request.auth.id"
    assert.equal(RULES.T7.listRule, own)
    assert.equal(RULES.T7.viewRule, own)
    assert.equal(RULES.T7.updateRule, own)
    assert.equal(RULES.T7.deleteRule, own)
    assert.equal(RULES.T7.createRule, null)
  })

  it("rel builds a relation field", () => {
    const field = rel("trip", "col123", {
      required: true,
      maxSelect: 1,
      onDelete: "cascade",
    })
    assert.equal(field.type, "relation")
    assert.equal(field.name, "trip")
    assert.equal(field.collectionId, "col123")
    assert.equal(field.required, true)
    assert.equal(field.maxSelect, 1)
    assert.equal(field.cascadeDelete, true)
    const bare = rel("scope", "scopes", { onDelete: "block" })
    assert.equal(bare.maxSelect, 1)
    assert.equal(bare.required, false)
    assert.equal(bare.cascadeDelete, false)
  })

  it("rel refuses a missing or unknown onDelete (error)", () => {
    assert.throws(() => rel("trip", "col123"), /onDelete/)
    assert.throws(() => rel("trip", "col123", { required: true }), /onDelete/)
    assert.throws(
      () => rel("trip", "col123", { onDelete: "wipe" }),
      /onDelete/
    )
    assert.throws(
      () => rel("trip", "col123", { onDelete: "" }),
      /onDelete/
    )
  })

  it("rel emits cascadeDelete from the named outcome (expected)", () => {
    const cascaded = rel("day", "days", { onDelete: "cascade", required: true })
    assert.equal(cascaded.cascadeDelete, true)
    const blocked = rel("user", "users", { onDelete: "block", required: true })
    assert.equal(blocked.cascadeDelete, false)
    const tolerated = rel("place", "places", {
      onDelete: "null-and-tolerate",
      required: false,
    })
    assert.equal(tolerated.cascadeDelete, false)
  })
})

describe("contract §5 inventory tracks the migrations", () => {
  it("names every shipped collection and no unshipped one", () => {
    const contract = [...contractInventory().keys()].sort()
    const shipped = [...migrationInventory().keys()]
      .filter(
        (name) =>
          name !== "published_media" &&
          name !== "invites" &&
          name !== "backup_targets" &&
          name !== "album_exclusions"
      )
      .sort()
    assert.deepEqual(contract, shipped)
  })

  it("gives each collection the template its migration applies", () => {
    const contract = contractInventory()
    const drift = []
    for (const [name, template] of migrationInventory()) {
      if (name === "scopes") continue
      // Contract still lists devices as T4. The amendment is a later change.
      if (name === "devices") {
        assert.equal(template, "T7")
        continue
      }
      if (name === "published_media") {
        assert.equal(template, "T1")
        continue
      }
      if (name === "invites") {
        assert.equal(template, "T5")
        continue
      }
      if (name === "backup_targets") {
        assert.equal(template, "T3")
        continue
      }
      if (name === "album_exclusions") {
        assert.equal(template, "T1")
        continue
      }
      if (name === "conflicts") {
        assert.equal(template, "T6")
        continue
      }
      const cell = contract.get(name)
      if (cell !== template) drift.push(`${name}: contract ${cell}, migration ${template}`)
    }
    assert.deepEqual(drift, [])
  })

  it("devices define() in migrations uses T7", () => {
    assert.equal(migrationInventory().get("devices"), "T7")
  })

  it("conflicts define() in migrations uses T6", () => {
    assert.equal(migrationInventory().get("conflicts"), "T6")
  })

  it("backup_targets define() in migrations uses T3", () => {
    assert.equal(migrationInventory().get("backup_targets"), "T3")
  })

  it("album_exclusions define() in migrations uses T1", () => {
    assert.equal(migrationInventory().get("album_exclusions"), "T1")
  })
})

describe("collection_rules define", () => {
  it("throws on an unknown template without touching PocketBase", () => {
    assert.throws(
      () => define({}, { id: "u" }, { id: "s" }, "widgets", "T9", []),
      /unknown template T9 for widgets/
    )
  })

  it("creates a scoped T1 collection and refuses an existing name", () => {
    const saved = []
    const prev = global.Collection
    global.Collection = function Collection(spec) {
      this.spec = spec
      this.id = "new-id"
    }
    try {
      const missing = {
        findCollectionByNameOrId() {
          throw new Error("missing")
        },
        save(col) {
          saved.push(col)
        },
      }
      const id = define(missing, { id: "u" }, { id: "s" }, "widgets", "T1", [
        { type: "text", name: "title" },
      ])
      assert.equal(id, "new-id")
      assert.equal(saved[0].spec.name, "widgets")
      assert.equal(saved[0].spec.listRule, RULES.T1.listRule)
      assert.equal(saved[0].spec.fields[0].name, "scope")
      assert.equal(saved[0].spec.fields[0].cascadeDelete, false)
      assert.equal(saved[0].spec.fields[1].name, "created_by")
      assert.equal(saved[0].spec.fields[1].cascadeDelete, false)
      assert.equal(saved[0].spec.fields[2].name, "title")
      assertAutodatePair(saved[0].spec.fields, 3)
      assert.equal(saved[0].spec.fields[5].name, "rev")
      assert.equal(saved[0].spec.fields[5].type, "number")
      assert.equal(saved[0].spec.fields[6].name, "contested_fields")
      assert.equal(saved[0].spec.fields[6].type, "json")
      assert.equal(saved[0].spec.fields.length, 7)
      assert.equal(saved[0].spec.indexes, undefined)

      const exists = {
        findCollectionByNameOrId() {
          return { id: "old" }
        },
        save() {},
      }
      assert.throws(
        () => define(exists, { id: "u" }, { id: "s" }, "widgets", "T1", []),
        (err) => {
          const msg = String(err && err.message)
          assert.match(msg, /already exists/)
          assert.match(msg, /widgets/)
          assert.match(msg, /this migration/)
          assert.equal(/applying 002/.test(msg), false)
          return true
        }
      )
    } finally {
      global.Collection = prev
    }
  })

  it("already-exists text names opts.migration when set", () => {
    const exists = {
      findCollectionByNameOrId() {
        return { id: "old" }
      },
      save() {},
    }
    assert.throws(
      () =>
        define(exists, { id: "u" }, { id: "s" }, "push_tokens", "T4", [], {
          migration: "003",
        }),
      /before applying 003/
    )
  })

  it("T5 is unscoped and indexes pass through", () => {
    const saved = []
    const prev = global.Collection
    global.Collection = function Collection(spec) {
      this.spec = spec
      this.id = "facts-id"
    }
    try {
      const app = {
        findCollectionByNameOrId() {
          throw new Error("missing")
        },
        save(col) {
          saved.push(col)
        },
      }
      define(app, { id: "u" }, { id: "s" }, "facts", "T5", [
        { type: "text", name: "key" },
      ], { indexes: ["CREATE INDEX idx_facts ON facts (key)"] })
      assert.equal(saved[0].spec.fields[0].name, "key")
      assertAutodatePair(saved[0].spec.fields, 1)
      assert.equal(
        saved[0].spec.fields.some((f) => f.name === "rev"),
        false
      )
      assert.equal(
        saved[0].spec.fields.some((f) => f.name === "contested_fields"),
        false
      )
      assert.equal(saved[0].spec.fields.length, 3)
      assert.deepEqual(saved[0].spec.indexes, [
        "CREATE INDEX idx_facts ON facts (key)",
      ])
      saved.length = 0
      define(app, { id: "u" }, { id: "s" }, "forced", "T5", [], { scoped: true })
      assert.equal(saved[0].spec.fields[0].name, "scope")
      assert.equal(saved[0].spec.fields[1].name, "created_by")
      assertAutodatePair(saved[0].spec.fields, 2)
      assert.equal(saved[0].spec.fields[4].name, "rev")
      assert.equal(saved[0].spec.fields[5].name, "contested_fields")
    } finally {
      global.Collection = prev
    }
  })

  it("define accepts T6 and locks create and delete", () => {
    const saved = []
    const prev = global.Collection
    global.Collection = function Collection(spec) {
      this.spec = spec
      this.id = "conflicts-id"
    }
    try {
      const app = {
        findCollectionByNameOrId() {
          throw new Error("missing")
        },
        save(col) {
          saved.push(col)
        },
      }
      const id = define(app, { id: "u" }, { id: "s" }, "conflicts", "T6", [
        { type: "text", name: "entity_ref" },
      ])
      assert.equal(id, "conflicts-id")
      assert.equal(saved[0].spec.listRule, RULES.T6.listRule)
      assert.equal(saved[0].spec.viewRule, RULES.T6.viewRule)
      assert.equal(saved[0].spec.updateRule, RULES.T6.updateRule)
      assert.equal(saved[0].spec.createRule, null)
      assert.equal(saved[0].spec.deleteRule, null)
      assert.equal(saved[0].spec.fields[0].name, "scope")
      assert.equal(saved[0].spec.fields[1].name, "created_by")
      assert.equal(saved[0].spec.fields[2].name, "entity_ref")
      assertAutodatePair(saved[0].spec.fields, 3)
      assert.equal(saved[0].spec.fields[5].name, "rev")
      assert.equal(saved[0].spec.fields[6].name, "contested_fields")
    } finally {
      global.Collection = prev
    }
  })

  it("define accepts T7 and keeps devices scoped", () => {
    const saved = []
    const prev = global.Collection
    global.Collection = function Collection(spec) {
      this.spec = spec
      this.id = "devices-id"
    }
    try {
      const app = {
        findCollectionByNameOrId() {
          throw new Error("missing")
        },
        save(col) {
          saved.push(col)
        },
      }
      const id = define(app, { id: "u" }, { id: "s" }, "devices", "T7", [
        rel("user", "u", { required: true, onDelete: "block" }),
      ])
      assert.equal(id, "devices-id")
      assert.equal(saved[0].spec.listRule, RULES.T7.listRule)
      assert.equal(saved[0].spec.viewRule, RULES.T7.viewRule)
      assert.equal(saved[0].spec.updateRule, RULES.T7.updateRule)
      assert.equal(saved[0].spec.deleteRule, RULES.T7.deleteRule)
      assert.equal(saved[0].spec.createRule, null)
      assert.equal(saved[0].spec.fields[0].name, "scope")
      assert.equal(saved[0].spec.fields[1].name, "created_by")
      assert.equal(saved[0].spec.fields[2].name, "user")
      assertAutodatePair(saved[0].spec.fields, 3)
      assert.equal(saved[0].spec.fields[5].name, "rev")
      assert.equal(saved[0].spec.fields[6].name, "contested_fields")
    } finally {
      global.Collection = prev
    }
  })
})
