/**
 * C6, TDD step 1.3: every relation names a delete outcome.
 *
 * The migration side is DERIVED, by replaying every UP step, so this gate reads
 * the relations the product actually has rather than a list anyone maintains.
 * Total in both directions: a relation with no outcome fails, and an outcome
 * naming a relation that does not exist fails too.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { deriveCollectionFields } from "./derive_fields.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const outcomes = require(join(root, "host/pb_hooks/delete_outcomes.js"))
const rules = require(join(root, "host/pb_hooks/collection_rules.js"))

const { specs } = deriveCollectionFields()

/** Every relation field in the replayed schema, as `collection.field`. */
function derivedRelations() {
  const found = new Map()
  for (const [name, spec] of specs) {
    for (const field of spec.fields) {
      if (field.type !== "relation") continue
      found.set(name + "." + field.name, field)
    }
  }
  return found
}

const relations = derivedRelations()

describe("delete outcomes vs migrations (C6)", () => {
  it("names an outcome for every relation the schema has (expected)", () => {
    const missing = []
    for (const key of relations.keys()) {
      const [collection, field] = key.split(".")
      if (!outcomes.outcomeFor(collection, field)) missing.push(key)
    }
    assert.deepEqual(missing, [])
  })

  it("names no relation the schema lacks (expected)", () => {
    const stale = []
    for (const key of Object.keys(outcomes.DELETE_OUTCOME)) {
      if (key.startsWith("*.")) {
        const field = key.slice(2)
        const any = [...relations.keys()].some((k) => k.endsWith("." + field))
        if (!any) stale.push(key)
        continue
      }
      if (!relations.has(key)) stale.push(key)
    }
    assert.deepEqual(stale, [])
  })

  it("gives every relation the field shape its outcome demands (expected)", () => {
    const drift = []
    for (const [key, field] of relations) {
      const [collection, name] = key.split(".")
      const entry = outcomes.outcomeFor(collection, name)
      if (!entry) continue
      const shape = outcomes.fieldShapeFor(entry)
      if (!!field.required !== shape.required) {
        drift.push(`${key}: ${entry.outcome} wants required ${shape.required}`)
      }
      if (!!field.cascadeDelete !== shape.cascadeDelete) {
        drift.push(`${key}: ${entry.outcome} wants cascadeDelete ${shape.cascadeDelete}`)
      }
    }
    assert.deepEqual(drift, [])
  })

  it("keeps cascade required and null optional (edge)", () => {
    const drift = []
    for (const [key, field] of relations) {
      const [collection, name] = key.split(".")
      const entry = outcomes.outcomeFor(collection, name)
      if (entry.outcome === outcomes.CASCADE && !field.required) {
        drift.push(key + ": a cascade child must be required")
      }
      if (entry.outcome === outcomes.BLOCK && Number(field.maxSelect) !== 1) {
        drift.push(key + ": block works only on a single relation")
      }
      if (entry.outcome === outcomes.NULLABLE && field.required) {
        drift.push(key + ": null-and-tolerate cannot be required")
      }
    }
    assert.deepEqual(drift, [])
  })

  it("the table is well formed and every row states a reason (expected)", () => {
    assert.deepEqual(outcomes.tableFaults(), [])
    outcomes.assertTable()
  })
})

describe("delete outcome table faults", () => {
  /** Run body with one extra row in the table, then take it out again. */
  function withRow(key, entry, body) {
    outcomes.DELETE_OUTCOME[key] = entry
    try {
      body()
    } finally {
      delete outcomes.DELETE_OUTCOME[key]
    }
  }

  it("fails an unknown outcome (error)", () => {
    withRow("widgets.thing", { outcome: "maybe", reason: "x" }, () => {
      assert.deepEqual(outcomes.tableFaults(), [
        "widgets.thing: unknown outcome 'maybe'",
      ])
      assert.throws(() => outcomes.assertTable(), /unknown outcome 'maybe'/)
    })
  })

  it("fails a row with no reason (error)", () => {
    withRow("widgets.thing", { outcome: "null", reason: "" }, () => {
      assert.deepEqual(outcomes.tableFaults(), ["widgets.thing: no reason"])
    })
  })

  it("fails a cascade enabled with no cited audit (error)", () => {
    withRow(
      "widgets.thing",
      { outcome: "cascade", enabled: true, enabledBy: null, reason: "r" },
      () => {
        const faults = outcomes.tableFaults()
        assert.equal(faults.length, 1)
        assert.match(faults[0], /no cited orphan audit/)
        assert.match(faults[0], /orphan-audit\.mjs/)
      }
    )
  })

  it("fails a non-cascade row that cites an audit (error)", () => {
    withRow(
      "widgets.thing",
      { outcome: "block", enabled: true, enabledBy: "report.md", reason: "r" },
      () => {
        assert.deepEqual(outcomes.tableFaults(), [
          "widgets.thing: enabledBy is for a cascade, and this row is block",
        ])
      }
    )
  })

  it("accepts a cascade enabled with a cited audit (edge)", () => {
    withRow(
      "widgets.thing",
      { outcome: "cascade", enabled: true, enabledBy: "report.md", reason: "r" },
      () => {
        assert.deepEqual(outcomes.tableFaults(), [])
        assert.deepEqual(outcomes.fieldShapeFor(outcomes.DELETE_OUTCOME["widgets.thing"]), {
          required: true,
          cascadeDelete: true,
        })
      }
    )
  })
})

describe("delete outcome lookups", () => {
  it("resolves the wildcard pair and nothing else (edge)", () => {
    assert.equal(outcomes.outcomeFor("checkins", "scope").outcome, outcomes.BLOCK)
    assert.equal(outcomes.outcomeFor("walks", "created_by").outcome, outcomes.BLOCK)
    assert.equal(outcomes.outcomeFor("walks", "no_such_field"), null)
    assert.deepEqual(outcomes.WILDCARD_FIELDS, ["scope", "created_by"])
  })

  it("fieldShapeFor refuses a missing or unknown entry (error)", () => {
    assert.throws(() => outcomes.fieldShapeFor(null), /no entry/)
    assert.throws(
      () => outcomes.fieldShapeFor({ outcome: "sometimes" }),
      /unknown outcome 'sometimes'/
    )
  })
})

/**
 * A stand-in for a LIVE collection's field list.
 *
 * Deliberately narrow: `getByName`, `removeByName` and `add`, and nothing else.
 * PocketBase 0.39's `FieldsList` offers no `get(i)`, and a stand-in that
 * offered one let `applyToCollection` ship an enumeration that threw on the
 * real server - the gate went green and the migration went red.
 */
function fakeCollection(name, fields) {
  const items = fields.map((f) => ({ ...f }))
  return {
    name,
    fields: {
      getByName(n) {
        const found = items.find((f) => f.name === n)
        if (!found) throw new Error("no field named " + n)
        return found
      },
      removeByName(n) {
        items.splice(items.findIndex((f) => f.name === n), 1)
      },
      add(f) {
        items.push(f)
      },
    },
    items,
  }
}

describe("applyToCollection", () => {
  const savedRelation = globalThis.RelationField

  function withCtor(body) {
    globalThis.RelationField = function (spec) {
      return { ...spec, type: "relation" }
    }
    try {
      body()
    } finally {
      globalThis.RelationField = savedRelation
    }
  }

  it("moves a relation onto the shape its outcome names (expected)", () => {
    withCtor(() => {
      const col = fakeCollection("notice_log", [
        {
          id: "rel1",
          name: "task",
          type: "relation",
          collectionId: "tasksId",
          required: true,
          maxSelect: 1,
        },
        { name: "detail", type: "text", required: false },
      ])
      assert.deepEqual(outcomes.applyToCollection(col), ["task"])
      const task = col.fields.getByName("task")
      assert.equal(task.required, false)
      assert.equal(task.cascadeDelete, false)
      assert.equal(task.id, "rel1", "the column id survives, so the data does")
    })
  })

  it("changes nothing when the shape already matches (edge)", () => {
    withCtor(() => {
      const col = fakeCollection("checkins", [
        {
          name: "trip",
          type: "relation",
          collectionId: "t",
          required: true,
          cascadeDelete: false,
        },
      ])
      assert.deepEqual(outcomes.applyToCollection(col), [])
    })
  })

  it("walks the table's rows, not the collection's fields (boundary)", () => {
    withCtor(() => {
      // `sources` is unscoped, so the two wildcard rows resolve to no field
      // here. A collection carrying a field the table never names is invisible
      // to this call by design - totality is the gate's job, off the replay.
      const col = fakeCollection("sources", [
        { name: "mystery", type: "relation", collectionId: "x", required: false },
      ])
      assert.deepEqual(outcomes.applyToCollection(col), [])
    })
  })

  it("skips a table row whose field is not a relation (edge)", () => {
    withCtor(() => {
      const col = fakeCollection("checkins", [
        { name: "trip", type: "text", required: false },
      ])
      assert.deepEqual(outcomes.applyToCollection(col), [])
    })
  })
})

describe("patchRelation", () => {
  const savedRelation = globalThis.RelationField

  function withCtor(body) {
    globalThis.RelationField = function (spec) {
      return { ...spec, type: "relation" }
    }
    try {
      body()
    } finally {
      globalThis.RelationField = savedRelation
    }
  }

  it("keeps the column id and every key it is not asked to change (expected)", () => {
    withCtor(() => {
      const col = fakeCollection("facts", [
        {
          id: "rel9",
          name: "source",
          type: "relation",
          collectionId: "srcId",
          maxSelect: 1,
          required: false,
          cascadeDelete: false,
        },
      ])
      rules.patchRelation(col, "source", { maxSelect: 8 })
      const field = col.fields.getByName("source")
      assert.equal(field.id, "rel9", "the id is what ties the object to its column")
      assert.equal(field.collectionId, "srcId")
      assert.equal(field.maxSelect, 8)
      assert.equal(field.required, false)
      assert.equal(field.cascadeDelete, false)
    })
  })

  it("refuses a field that is not a relation (error)", () => {
    withCtor(() => {
      const col = fakeCollection("days", [{ name: "note", type: "text" }])
      assert.throws(
        () => rules.patchRelation(col, "note", { required: true }),
        /days\.note is a text/
      )
    })
  })

  it("refuses a realm with no RelationField (error)", () => {
    globalThis.RelationField = undefined
    try {
      const col = fakeCollection("facts", [
        { name: "source", type: "relation", collectionId: "s" },
      ])
      assert.throws(
        () => rules.patchRelation(col, "source", { required: true }),
        /RelationField is not defined in this realm/
      )
    } finally {
      globalThis.RelationField = savedRelation
    }
  })
})

describe("fieldOrNull", () => {
  it("answers null where getByName throws (edge)", () => {
    const col = fakeCollection("days", [{ name: "note", type: "text" }])
    assert.equal(outcomes.fieldOrNull(col, "missing"), null)
    assert.equal(outcomes.fieldOrNull(col, "note").name, "note")
  })
})

describe("fieldType", () => {
  it("reads a plain string and a bound method alike (boundary)", () => {
    // On the live server `type` is Field.Type(), a method. A comparison against
    // `String(field.type)` there is the source of a native function, so it
    // never matches "relation" and the migration silently patches nothing.
    assert.equal(rules.fieldType({ type: "relation" }), "relation")
    assert.equal(
      rules.fieldType({
        type() {
          return "relation"
        },
      }),
      "relation"
    )
  })

  it("answers empty for nothing, and for a method that throws (error)", () => {
    assert.equal(rules.fieldType(null), "")
    assert.equal(rules.fieldType({}), "")
    assert.equal(
      rules.fieldType({
        type() {
          throw new Error("no")
        },
      }),
      ""
    )
  })
})
