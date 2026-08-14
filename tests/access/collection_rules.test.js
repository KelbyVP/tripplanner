/**
 * Shared RULES + define helper. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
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
