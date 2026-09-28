/**
 * Shared RULES + define helper. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync, readdirSync } from "node:fs"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const {
  AUTH,
  SM,
  SE,
  SO,
  BY,
  PARTICIPANT,
  OWN_USER,
  RULES,
  TEMPLATE_OF,
  rel,
  define,
  applyTemplate,
} = require(join(root, "host/pb_hooks/collection_rules.js"))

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

/**
 * Collection name to the template it is CREATED with, from every define() call.
 *
 * Deliberately not the answer to "what template does it carry now". `devices`
 * is created T4 in 002 and moved to T7 in 020, and `conflicts` T1 in 002 and T6
 * in 020, so a regex over the migrations reports the create and misses the
 * move. TEMPLATE_OF is the one home for the current answer; this map exists
 * only to prove every created collection is named there, in both directions.
 */
function migrationInventory() {
  const dir = join(root, "host/pb_migrations")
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

/** Collections a migration MOVES to another template, as a name set. */
function migrationMoves() {
  const dir = join(root, "host/pb_migrations")
  const moved = new Set()
  for (const file of readdirSync(dir).sort()) {
    if (!file.endsWith(".js")) continue
    const text = readFileSync(join(dir, file), "utf8")
    const re = /applyTemplate\(app, "([a-z_]+)"\)/g
    let m
    while ((m = re.exec(text))) moved.add(m[1])
  }
  return moved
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

  it("T6 reads to participants or owners, and never creates or deletes", () => {
    const read = AUTH + " && " + SM + " && (" + PARTICIPANT + " || " + SO + ")"
    assert.equal(RULES.T6.listRule, read)
    assert.equal(RULES.T6.viewRule, read)
    assert.equal(RULES.T6.updateRule, read)
    assert.equal(RULES.T6.createRule, null)
    assert.equal(RULES.T6.deleteRule, null)
    // The membership conjunct is load-bearing: without it a removed member goes
    // on reading the scope's conflict history through `participants` (I1).
    assert.ok(RULES.T6.listRule.includes(SM))
    assert.ok(RULES.T6.updateRule.includes(SM))
  })

  it("T7 keys on user and leaves create to the register route", () => {
    assert.equal(OWN_USER, "user = @request.auth.id")
    assert.equal(RULES.T7.listRule, AUTH + " && " + OWN_USER)
    assert.equal(RULES.T7.viewRule, AUTH + " && " + OWN_USER)
    assert.equal(RULES.T7.updateRule, AUTH + " && " + OWN_USER)
    assert.equal(RULES.T7.deleteRule, AUTH + " && " + OWN_USER)
    assert.equal(RULES.T7.createRule, null)
    // T7 never keys created_by - that was T4, and it is the C12 defect.
    assert.equal(RULES.T7.listRule.includes(BY), false)
  })

  it("contract section 4 publishes the live T6 and T7 strings", () => {
    assert.equal(contractText.includes(RULES.T6.listRule), true)
    assert.equal(contractText.includes(RULES.T7.listRule), true)
  })

  it("rel builds a relation field", () => {
    const field = rel("trip", "col123", { required: true, maxSelect: 1 })
    assert.equal(field.type, "relation")
    assert.equal(field.name, "trip")
    assert.equal(field.collectionId, "col123")
    assert.equal(field.required, true)
    assert.equal(field.maxSelect, 1)
    const bare = rel("scope", "scopes")
    assert.equal(bare.maxSelect, 1)
    assert.equal(bare.required, false)
  })
})

describe("contract section 5 inventory equals TEMPLATE_OF (step 1.13)", () => {
  it("names every collection TEMPLATE_OF names, and no other (expected)", () => {
    const contract = [...contractInventory().keys()].sort()
    const declared = Object.keys(TEMPLATE_OF).sort()
    assert.deepEqual(contract, declared)
  })

  it("gives each collection the template TEMPLATE_OF carries (expected)", () => {
    const contract = contractInventory()
    const drift = []
    for (const name of Object.keys(TEMPLATE_OF)) {
      const cell = contract.get(name)
      if (cell !== TEMPLATE_OF[name]) {
        drift.push(name + ": contract " + cell + ", TEMPLATE_OF " + TEMPLATE_OF[name])
      }
    }
    assert.deepEqual(drift, [])
  })

  it("TEMPLATE_OF names every collection a migration creates (expected)", () => {
    const created = [...migrationInventory().keys()].sort()
    const declared = Object.keys(TEMPLATE_OF).sort()
    assert.deepEqual(created, declared)
  })

  it("every template move is applied by a migration (edge)", () => {
    const created = migrationInventory()
    const moved = migrationMoves()
    assert.ok(moved.size > 0, "020 moves devices and conflicts")
    // 023_trip_items.js calls applyTemplate on its ADOPT branch, not a move:
    // trip_items was built by hand on production before any migration knew it,
    // and the branch aligns those rules to TEMPLATE_OF through the one writer.
    // A fresh replay never runs it - define() births the collection straight
    // into T5 - so the scan cannot see the branch and the alignment is typed
    // here. A collection on this list must still be born on the template it
    // carries, which the deepEqual below holds.
    const adoptions = new Set(["trip_items"])
    for (const name of moved) {
      if (adoptions.has(name)) {
        assert.equal(created.get(name), TEMPLATE_OF[name])
        continue
      }
      assert.notEqual(
        created.get(name),
        TEMPLATE_OF[name],
        name + " is moved to the template it was already created with"
      )
    }
    const unmoved = []
    for (const [name, template] of created) {
      if (name === "scopes") continue
      if (template !== TEMPLATE_OF[name] && !moved.has(name)) unmoved.push(name)
    }
    assert.deepEqual(unmoved, [])
  })
})

describe("applyTemplate", () => {
  it("writes the five RULES strings and saves (expected)", () => {
    const collection = { name: "devices" }
    const saved = []
    const app = {
      findCollectionByNameOrId: () => collection,
      save: (c) => saved.push(c),
    }
    assert.equal(applyTemplate(app, "devices"), "T7")
    assert.equal(collection.listRule, RULES.T7.listRule)
    assert.equal(collection.viewRule, RULES.T7.viewRule)
    assert.equal(collection.createRule, null)
    assert.equal(collection.updateRule, RULES.T7.updateRule)
    assert.equal(collection.deleteRule, RULES.T7.deleteRule)
    assert.equal(saved.length, 1)
  })

  it("refuses a collection with no template and a special one (error)", () => {
    const app = { findCollectionByNameOrId: () => ({}), save() {} }
    assert.throws(() => applyTemplate(app, "widgets"), /no rule template/)
    assert.throws(() => applyTemplate(app, "scopes"), /no rule template/)
  })

  it("refuses a TEMPLATE_OF entry RULES has no shape for (error)", () => {
    TEMPLATE_OF.widgets = "T9"
    try {
      const app = { findCollectionByNameOrId: () => ({}), save() {} }
      assert.throws(() => applyTemplate(app, "widgets"), /unknown template T9/)
    } finally {
      delete TEMPLATE_OF.widgets
    }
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
      assert.equal(saved[0].spec.fields[1].name, "created_by")
      assert.equal(saved[0].spec.fields[2].name, "title")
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
      assert.deepEqual(saved[0].spec.indexes, [
        "CREATE INDEX idx_facts ON facts (key)",
      ])
      saved.length = 0
      define(app, { id: "u" }, { id: "s" }, "forced", "T5", [], { scoped: true })
      assert.equal(saved[0].spec.fields[0].name, "scope")
    } finally {
      global.Collection = prev
    }
  })
})
