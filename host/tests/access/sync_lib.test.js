/**
 * The conflict mechanism, pure half (TDD 6.9, steps 1.2 tail and 1.9).
 *
 * Every row of the 6.9 outcome table gets a case, both directions of the
 * "a delete never wins over an unseen edit" rule get one, and the participants
 * derivation gets the case the T6 rule depends on: an empty list is refused,
 * because a conflict nobody can read is worse than no conflict row at all.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const sync = require(join(repoRoot(), "host/pb_hooks/sync_lib.js"))

describe("nextRev", () => {
  it("counts up from the stored value (expected)", () => {
    assert.equal(sync.nextRev(1), 2)
    assert.equal(sync.nextRev(41), 42)
  })

  it("treats an absent, junk or negative rev as zero (edge)", () => {
    assert.equal(sync.nextRev(undefined), 1)
    assert.equal(sync.nextRev(null), 1)
    assert.equal(sync.nextRev("nine"), 1)
    assert.equal(sync.nextRev(-4), 1)
    assert.equal(sync.nextRev(2.7), 3)
  })

  it("applyRev stamps the record and reads what is there (expected)", () => {
    const values = { rev: 3 }
    const record = {
      get: (k) => values[k],
      set: (k, v) => {
        values[k] = v
      },
    }
    sync.applyRev(record)
    assert.equal(values.rev, 4)
    sync.applyRev(record)
    assert.equal(values.rev, 5)
  })
})

describe("decideField - the 6.9 table", () => {
  const base = { baseRev: 4, serverRev: 7, baseValue: "a", serverValue: "b", incomingValue: "c" }

  it("equal revs apply sequentially (expected)", () => {
    assert.equal(
      sync.decideField({ ...base, baseRev: 7 }),
      sync.SEQUENTIAL
    )
  })

  it("lower rev with an untouched server value applies independently (expected)", () => {
    assert.equal(
      sync.decideField({ ...base, serverValue: "a" }),
      sync.INDEPENDENT
    )
  })

  it("lower rev where both sides already agree is convergent (edge)", () => {
    assert.equal(
      sync.decideField({ ...base, incomingValue: "b" }),
      sync.CONVERGENT
    )
  })

  it("lower rev with two different values conflicts (expected)", () => {
    assert.equal(sync.decideField(base), sync.CONFLICT)
  })

  it("compares by value, not by reference (boundary)", () => {
    assert.equal(
      sync.decideField({
        baseRev: 1,
        serverRev: 2,
        baseValue: { a: 1, b: 2 },
        serverValue: { b: 2, a: 1 },
        incomingValue: { a: 9 },
      }),
      sync.INDEPENDENT
    )
    assert.equal(sync.sameValue({ x: [1, 2] }, { x: [1, 2] }), true)
    assert.equal(sync.sameValue({ x: [1, 2] }, { x: [2, 1] }), false)
  })

  it("takes no argument bag at all (error)", () => {
    // baseRev NaN and serverRev NaN are not equal, so this cannot read as
    // "sequential apply" by accident.
    assert.equal(sync.decideField(), sync.INDEPENDENT)
  })
})

describe("decideRow", () => {
  const server = { rev: 7, deleted: false, values: { title: "server", note: "same" } }

  it("applies every field when the writer saw this rev (expected)", () => {
    const out = sync.decideRow(
      {
        user_id: "u1",
        updated_at: "2026-09-03T10:00:00Z",
        base_rev: 7,
        changed: { title: { base: "server", value: "mine" } },
      },
      server
    )
    assert.equal(out.outcome, sync.SEQUENTIAL)
    assert.deepEqual(out.apply, { title: "mine" })
    assert.deepEqual(out.conflicts, [])
  })

  it("contests only the field two writers disagree on (expected)", () => {
    const out = sync.decideRow(
      {
        user_id: "u2",
        updated_at: "t",
        base_rev: 4,
        changed: {
          title: { base: "old", value: "mine" },
          note: { base: "same", value: "note2" },
        },
      },
      server
    )
    assert.equal(out.outcome, sync.CONFLICT)
    assert.deepEqual(out.conflicts, ["title"])
    assert.deepEqual(out.apply, { note: "note2" })
    assert.deepEqual(out.versions, [
      { field: "title", by: "u2", at: "t", value: "mine" },
    ])
  })

  it("writes nothing for a convergent field (edge)", () => {
    const out = sync.decideRow(
      {
        user_id: "u2",
        base_rev: 4,
        changed: { title: { base: "old", value: "server" } },
      },
      server
    )
    assert.deepEqual(out.apply, {})
    assert.deepEqual(out.conflicts, [])
    assert.equal(out.outcome, sync.SEQUENTIAL)
  })

  it("deletes only when the writer saw this rev (expected)", () => {
    const out = sync.decideRow({ deleted: true, base_rev: 7, user_id: "u1" }, server)
    assert.equal(out.outcome, sync.DELETE)
    assert.deepEqual(out.conflicts, [])
  })

  it("never lets a delete win over an unseen edit (expected)", () => {
    const out = sync.decideRow({ deleted: true, base_rev: 4, user_id: "u1", updated_at: "t" }, server)
    assert.equal(out.outcome, sync.CONFLICT)
    assert.deepEqual(out.conflicts, [sync.DELETED_FIELD])
    assert.deepEqual(out.versions, [
      { field: "__deleted", by: "u1", at: "t", value: true },
    ])
  })

  it("contests an edit that lands on a row the server deleted (expected)", () => {
    const out = sync.decideRow(
      { base_rev: 7, user_id: "u3", updated_at: "t", changed: { title: { base: "x", value: "y" } } },
      { rev: 7, deleted: true, values: {} }
    )
    assert.equal(out.outcome, sync.CONFLICT)
    assert.deepEqual(out.conflicts, [sync.DELETED_FIELD])
    assert.deepEqual(out.versions[0].value, false)
  })

  it("survives an empty envelope and an empty server row (error)", () => {
    const out = sync.decideRow(null, null)
    assert.equal(out.outcome, sync.SEQUENTIAL)
    assert.deepEqual(out.apply, {})
    // base_rev absent reads as -1, which equals no server rev, so nothing is
    // applied sequentially by accident.
    const junk = sync.decideRow({ base_rev: "x", changed: "nope" }, { rev: "y", values: 3 })
    assert.deepEqual(junk.apply, {})
  })

  it("orders the fields it walks, so two runs agree (boundary)", () => {
    const out = sync.decideRow(
      {
        user_id: "u",
        base_rev: 1,
        changed: {
          zeta: { base: "a", value: "1" },
          alpha: { base: "a", value: "2" },
        },
      },
      { rev: 9, values: { zeta: "z", alpha: "b" } }
    )
    assert.deepEqual(out.conflicts, ["alpha", "zeta"])
  })
})

describe("participants and contested fields", () => {
  it("unions versions[].by in first-seen order (expected)", () => {
    assert.deepEqual(
      sync.participantsFrom([
        { by: "u1" },
        { by: "u2" },
        { by: "u1" },
        { by: "  " },
        {},
        null,
      ]),
      ["u1", "u2"]
    )
    assert.deepEqual(sync.participantsFrom("nope"), [])
  })

  it("contestedAfter unions and sorts (expected)", () => {
    assert.deepEqual(sync.contestedAfter(["b"], ["a", "b", ""]), ["a", "b"])
    assert.deepEqual(sync.contestedAfter(null, null), [])
  })

  it("decideConflictRow refuses a row with no author (error)", () => {
    const out = sync.decideConflictRow({ versions: [] })
    assert.deepEqual(out.participants, [])
    assert.equal(out.errors.length, 1)
    assert.match(out.errors[0], /names no author/)
    // The reason matters: the T6 rule reads participants, so an empty list
    // hides the row from the people contesting it.
    assert.match(out.errors[0], /hide this row/)
  })

  it("reads versions and contested_fields in every stored json shape (edge)", () => {
    // PocketBase hands a json column back as an object, as text or as raw
    // bytes. Reading the stored list as "not a list" refused every conflicts
    // row the reference fixture has always written.
    assert.deepEqual(
      sync.decideConflictRow({ versions: '[{"by":"u1"},{"by":"u2"}]' }).participants,
      ["u1", "u2"]
    )
    const bytes = [...'[{"by":"u3"}]'].map((c) => c.charCodeAt(0))
    assert.deepEqual(sync.decideConflictRow({ versions: bytes }).participants, ["u3"])
    assert.deepEqual(sync.contestedAfter('["a"]', ["b"]), ["a", "b"])
    assert.deepEqual(sync.contestedAfter("", ["b"]), ["b"])
  })

  it("decideConflictRow refuses a versions value that is not a list (error)", () => {
    const out = sync.decideConflictRow({ versions: { by: "u1" } })
    assert.equal(out.errors[0], "conflicts.versions must be a list")
    assert.equal(out.errors.length, 2)
  })

  it("decideConflictRow names the participants of a real row (expected)", () => {
    const out = sync.decideConflictRow({
      versions: [{ by: "u1", field: "title" }, { by: "u2", field: "title" }],
    })
    assert.deepEqual(out.participants, ["u1", "u2"])
    assert.deepEqual(out.errors, [])
    assert.deepEqual(sync.decideConflictRow(null).participants, [])
  })
})
