/**
 * The orphan audit (TDD step 1.15, gap C6, decision K4).
 *
 * The whole walk is injected, so the audit is exercised with no server: what
 * has to be right is that every relation of the table is visited (both
 * wildcards expanded), that an orphan is counted once per dangling id, and that
 * the report says CLEAN only when nothing dangles - a cascade is enabled off
 * this report, and a false CLEAN deletes rows nobody named.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import {
  relationsToAudit,
  idsOf,
  auditRelation,
  runAudit,
  formatLine,
  formatReport,
  targetResolver,
} from "../../tools/orphan-audit.mjs"

const require = createRequire(import.meta.url)
const outcomes = require(join(repoRoot(), "host/pb_hooks/delete_outcomes.js"))

const TABLE = {
  "*.scope": { outcome: "block", enabled: true, reason: "r" },
  "days.trip": { outcome: "cascade", enabled: false, reason: "r" },
  "expenses.day": { outcome: "null", enabled: true, reason: "r" },
}

describe("relationsToAudit", () => {
  it("expands a wildcard across every collection (expected)", () => {
    const rows = relationsToAudit(TABLE, ["days", "expenses"])
    assert.deepEqual(
      rows.map((r) => r.collection + "." + r.field),
      ["days.scope", "days.trip", "expenses.day", "expenses.scope"]
    )
  })

  it("visits every relation the live table names (expected)", () => {
    const rows = relationsToAudit(outcomes.DELETE_OUTCOME, ["days", "checkins"])
    const named = new Set(rows.map((r) => r.collection + "." + r.field))
    assert.equal(named.has("days.scope"), true)
    assert.equal(named.has("checkins.created_by"), true)
    assert.equal(named.has("album_media.memory"), true)
  })
})

describe("idsOf", () => {
  it("reads a single, a multi and an expanded relation (edge)", () => {
    assert.deepEqual(idsOf("a"), ["a"])
    assert.deepEqual(idsOf(["a", "b"]), ["a", "b"])
    assert.deepEqual(idsOf([{ id: "a" }, { id: "" }]), ["a"])
    assert.deepEqual(idsOf(null), [])
    assert.deepEqual(idsOf(""), [])
  })
})

describe("auditRelation", () => {
  const rows = {
    days: [
      { id: "d1", trip: "t1" },
      { id: "d2", trip: "gone" },
      { id: "d3" },
    ],
  }
  const io = {
    async readRows(collection) {
      if (!rows[collection]) throw new Error("collection " + collection + " missing")
      return rows[collection]
    },
    async parentExists(collection, field, id) {
      return id !== "gone"
    },
  }

  it("counts one orphan and keeps an example (expected)", async () => {
    const out = await auditRelation(
      { collection: "days", field: "trip", entry: TABLE["days.trip"] },
      io
    )
    assert.equal(out.read, 2, "a row with no key at all is not read")
    assert.equal(out.orphans, 1)
    assert.deepEqual(out.examples, ["d2 -> gone"])
  })

  it("skips a collection it cannot read rather than reporting clean (error)", async () => {
    const out = await auditRelation(
      { collection: "nope", field: "scope", entry: TABLE["*.scope"] },
      io
    )
    assert.match(out.skipped, /collection nope missing/)
    assert.equal(out.orphans, undefined)
  })

  it("caps the examples at five (boundary)", async () => {
    const many = {
      async readRows() {
        return Array.from({ length: 9 }, (_, i) => ({ id: "r" + i, trip: "gone" }))
      },
      async parentExists() {
        return false
      },
    }
    const out = await auditRelation(
      { collection: "days", field: "trip", entry: TABLE["days.trip"] },
      many
    )
    assert.equal(out.orphans, 9)
    assert.equal(out.examples.length, 5)
  })
})

describe("the report", () => {
  const io = {
    async readRows(collection) {
      if (collection === "days") return [{ id: "d1", trip: "gone", scope: "s1" }]
      return [{ id: "e1", day: "d1", scope: "s1" }]
    },
    async parentExists(collection, field, id) {
      return id !== "gone"
    },
  }

  it("says DIRTY and names the relation when a row dangles (expected)", async () => {
    const results = await runAudit(TABLE, ["days", "expenses"], io)
    const report = formatReport(results)
    assert.match(report, /ORPHAN_AUDIT_DIRTY 1 relations carry orphans: days\.trip/)
    assert.match(report, /ORPHANS 1 {4}days\.trip/)
    assert.match(report, /cascade\/disabled/)
  })

  it("says CLEAN only when nothing dangles (expected)", async () => {
    const clean = {
      readRows: io.readRows,
      async parentExists() {
        return true
      },
    }
    const results = await runAudit(TABLE, ["days", "expenses"], clean)
    assert.match(formatReport(results), /ORPHAN_AUDIT_CLEAN 4 relations/)
  })

  it("prints a skipped relation as SKIP, never as clean (error)", () => {
    assert.match(
      formatLine({ collection: "x", field: "y", skipped: "unreadable" }),
      /^SKIP {2}x\.y {2}unreadable$/
    )
  })

  it("names an enabled cascade as enabled (boundary)", () => {
    const line = formatLine({
      collection: "days",
      field: "trip",
      entry: { outcome: "cascade", enabled: true },
      orphans: 0,
      read: 3,
    })
    assert.match(line, /cascade\/enabled/)
  })
})

describe("targetResolver", () => {
  const schema = [
    {
      id: "c1",
      name: "days",
      fields: [
        { name: "trip", type: "relation", collectionId: "c2" },
        { name: "date", type: "date" },
      ],
    },
    { id: "c2", name: "trips", fields: [] },
  ]

  it("reads the target off the live schema (expected)", () => {
    const targetOf = targetResolver(schema)
    assert.equal(targetOf("days", "trip"), "trips")
  })

  it("answers empty where there is nothing to follow (edge)", () => {
    const targetOf = targetResolver(schema)
    assert.equal(targetOf("days", "date"), "", "a non-relation follows nothing")
    assert.equal(targetOf("days", "missing"), "")
    assert.equal(targetOf("nope", "trip"), "")
    assert.equal(targetResolver(null)("days", "trip"), "")
  })

  it("answers empty for a target collection that is gone (boundary)", () => {
    const targetOf = targetResolver([
      { id: "c1", name: "days", fields: [{ name: "trip", type: "relation", collectionId: "c9" }] },
    ])
    assert.equal(targetOf("days", "trip"), "")
  })
})
