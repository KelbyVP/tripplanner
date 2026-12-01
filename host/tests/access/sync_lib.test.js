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
const sync = require(join(repoRoot(), "host/pb_hooks/shared/sync_lib.js"))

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

/**
 * I-2. The contract `decideField` makes with whoever reads the server value.
 *
 * Every value here is compared by `sameValue`, which is `stableStringify`
 * equality, so a caller must hand it the PLAIN value of a field. PocketBase
 * hands a JSON column back as `types.JSONRaw` - a byte slice - and the JSVM
 * sees an array of numbers, which is equal to no object a client ever sent.
 * `pack_lib.normalizeJson` is the tree's one reader of a stored json column
 * and `routes_lib` is what calls it; these two cases are why it has to.
 */
describe("decideField over a JSON column (I-2)", () => {
  const packLib = require(join(repoRoot(), "host/pb_hooks/shared/pack_lib.js"))
  const bytes = [...'{"i1":"owned"}'].map((c) => c.charCodeAt(0))

  it("says INDEPENDENT once the stored bytes are read as a value (expected)", () => {
    assert.equal(
      sync.decideField({
        baseRev: 6,
        serverRev: 7,
        baseValue: { i1: "owned" },
        serverValue: packLib.normalizeJson(bytes),
        incomingValue: { i1: "packed" },
      }),
      sync.INDEPENDENT
    )
  })

  it("says CONFLICT while the bytes are compared as bytes (error)", () => {
    // The defect this closes: a tap nobody contested came back a conflict and
    // the row kept the state the tap had just changed.
    assert.equal(
      sync.decideField({
        baseRev: 6,
        serverRev: 7,
        baseValue: { i1: "owned" },
        serverValue: bytes,
        incomingValue: { i1: "packed" },
      }),
      sync.CONFLICT
    )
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

/**
 * The push gate (review of step 1.14).
 *
 * `POST /api/tp/sync/push` writes with server privilege, so no rule template
 * runs on the save it makes. Membership alone is the T1 LIST rule, not any
 * template's update rule, so a route that checks only membership hands every
 * scope member the edit and delete rights of a T2 author, a T3 owner, a T4
 * author and a T7 device owner. Contract 7.6 ruling 1 says the opposite in so
 * many words: "authorship decides who edits a T2 or T4 row".
 *
 * The gate is therefore the template's own update and delete rules, read out of
 * RULES rather than restated: each conjunct is a list of alternatives and the
 * caller must satisfy one of each.
 */
/**
 * D-4: the question PRIOR to the template gate.
 *
 * `pushConjuncts` answers "may this caller write this row?". It never answered
 * "does this collection sync at all?", so `POST /api/tp/sync/push` merged into
 * whatever the body named - `devices` included, whose only writer is
 * POST /api/tp/register. The answer is the step 3.6 pack the client's own
 * registry reads, so this suite asserts the reading rather than a list of
 * names: a pack row that moves moves the gate with it.
 */
describe("isPushable (does this collection sync at all)", () => {
  const pack = require(join(repoRoot(), "host/pb_hooks/synced_collections_pack.js"))

  it("names exactly the collections the pack lists (expected)", () => {
    assert.deepEqual(
      sync.syncedCollections().slice().sort(),
      pack.syncs.map((row) => row.name).sort()
    )
    for (const row of pack.syncs) assert.equal(sync.isPushable(row.name), true)
  })

  it("refuses every collection the pack holds back (error)", () => {
    assert.ok(pack.not_yet.length > 0)
    for (const row of pack.not_yet) {
      assert.equal(sync.isPushable(row.name), false, row.name + " must not sync")
    }
  })

  it("refuses a name the pack does not carry, and an empty one (boundary)", () => {
    assert.equal(sync.isPushable("scratch"), false)
    assert.equal(sync.isPushable(""), false)
    assert.equal(sync.isPushable(null), false)
    assert.equal(sync.isPushable(undefined), false)
    assert.equal(sync.isPushable("  packing_plans  "), true)
  })
})

describe("pushConjuncts (the update and delete rules, as a decision)", () => {
  it("mirrors each template's update rule (expected)", () => {
    assert.deepEqual(sync.pushConjuncts("T1", "update"), [["editors"]])
    assert.deepEqual(sync.pushConjuncts("T2", "update"), [["members"], ["created_by"]])
    assert.deepEqual(sync.pushConjuncts("T3", "update"), [["owners"]])
    assert.deepEqual(sync.pushConjuncts("T4", "update"), [["created_by"]])
    assert.deepEqual(sync.pushConjuncts("T6", "update"), [
      ["members"],
      ["participants", "owners"],
    ])
    assert.deepEqual(sync.pushConjuncts("T7", "update"), [["user"]])
  })

  it("refuses where the template publishes no rule (error)", () => {
    assert.equal(sync.pushConjuncts("T5", "update"), null)
    assert.equal(sync.pushConjuncts("T5", "delete"), null)
    assert.equal(sync.pushConjuncts("T6", "delete"), null)
    assert.equal(sync.pushConjuncts("special", "update"), null)
    assert.equal(sync.pushConjuncts("", "update"), null)
    assert.equal(sync.pushConjuncts("T1", "list"), null)
  })

  it("names a delete rule for every template that publishes one (expected)", () => {
    assert.deepEqual(sync.pushConjuncts("T1", "delete"), [["editors"]])
    assert.deepEqual(sync.pushConjuncts("T2", "delete"), [["members"], ["created_by"]])
    assert.deepEqual(sync.pushConjuncts("T7", "delete"), [["user"]])
  })

  it("satisfiedBy needs one alternative of every conjunct (expected)", () => {
    const t2 = sync.pushConjuncts("T2", "update")
    assert.equal(sync.satisfiedBy(t2, { members: true, created_by: true }), true)
    assert.equal(sync.satisfiedBy(t2, { members: true }), false)
    assert.equal(sync.satisfiedBy(t2, { created_by: true }), false)
    const t6 = sync.pushConjuncts("T6", "update")
    assert.equal(sync.satisfiedBy(t6, { members: true, owners: true }), true)
    assert.equal(sync.satisfiedBy(t6, { members: true, participants: true }), true)
    assert.equal(sync.satisfiedBy(t6, { participants: true }), false)
  })

  it("satisfiedBy refuses a null rule and tolerates an empty bag (boundary)", () => {
    assert.equal(sync.satisfiedBy(null, { members: true }), false)
    assert.equal(sync.satisfiedBy([["editors"]], null), false)
    assert.equal(sync.satisfiedBy([], { members: true }), false)
  })
})

/**
 * The pull gate (step 3.6 remainder, the twinned set's read half).
 *
 * `GET /api/tp/sync/pull` reads with server privilege, so no rule template
 * runs on the list it makes either - the route is the only gate there is, and
 * the rule a read answers to is the template's LIST rule. Membership alone
 * would hand every scope member the read of a T3 owner's backup target and a
 * T4 author's push token; the template decides, read out of RULES rather than
 * restated, the same way `pushConjuncts` reads the write rules.
 */
describe("pullConjuncts (the list rule, as a decision)", () => {
  it("mirrors each template's list rule (expected)", () => {
    assert.deepEqual(sync.pullConjuncts("T1"), [["members"]])
    assert.deepEqual(sync.pullConjuncts("T2"), [["members"]])
    // T3's WRITE rules are owner-gated; its read is the T1 membership read.
    assert.deepEqual(sync.pullConjuncts("T3"), [["members"]])
    assert.deepEqual(sync.pullConjuncts("T4"), [["created_by"]])
    assert.deepEqual(sync.pullConjuncts("T6"), [
      ["members"],
      ["participants", "owners"],
    ])
    assert.deepEqual(sync.pullConjuncts("T7"), [["user"]])
  })

  it("refuses where the template publishes no read rule (error)", () => {
    assert.equal(sync.pullConjuncts("T5"), null)
    assert.equal(sync.pullConjuncts("special"), null)
    assert.equal(sync.pullConjuncts(""), null)
    assert.equal(sync.pullConjuncts(undefined), null)
  })

  it("satisfiedBy needs one alternative of every conjunct (expected)", () => {
    const t6 = sync.pullConjuncts("T6")
    assert.equal(sync.satisfiedBy(t6, { members: true, owners: true }), true)
    assert.equal(sync.satisfiedBy(t6, { members: true, participants: true }), true)
    assert.equal(sync.satisfiedBy(t6, { members: true }), false)
    // The authentication atom is asked by the route, never carried here.
    const t1 = sync.pullConjuncts("T1")
    assert.equal(sync.satisfiedBy(t1, { members: true }), true)
    assert.equal(sync.satisfiedBy(t1, {}), false)
  })
})

/**
 * D-3: the resolution half of the conflict mechanism.
 *
 * Phase 1 built the merge and stopped. `contested_fields` was unioned and never
 * cleared and nothing ever wrote `conflicts.resolution`, so the first conflict
 * on a row flagged it for the life of the trip and a screen painting that flag
 * painted a warning nobody could dismiss.
 *
 * The rule is 6.9 pass 1, not an invention: "A tap is a PROPOSAL, not a
 * resolution. Agreement of all participants, or owner override, clears
 * contested." So a push proposes on the fields it wrote with knowledge -
 * SEQUENTIAL (its base_rev is the server rev, so it saw every version) and
 * CONVERGENT (both sides already hold that value) - and the contest ends only
 * when every standing proposal is the value the server now holds, or a scope
 * owner overrides. INDEPENDENT proposes nothing: its writer never saw the rev
 * that made the row contested.
 */
describe("resolution - what ends a contest (D-3, 6.9 pass 1)", () => {
  it("an informed write proposes on every field it names, and on the delete question (expected)", () => {
    const out = sync.decideRow(
      {
        user_id: "u1",
        base_rev: 7,
        changed: {
          place_name: { base: "Halifax", value: "Halifax NS" },
          country: { base: "Canada", value: "Canada CA" },
        },
      },
      { rev: 7, values: { place_name: "Halifax", country: "Canada" } }
    )
    assert.equal(out.outcome, sync.SEQUENTIAL)
    // A writer at the current rev saw the delete contest and did not delete, so
    // it has spoken to `__deleted` as well.
    assert.deepEqual(out.proposed, [sync.DELETED_FIELD, "country", "place_name"])
  })

  it("a convergent field is a proposal and an independent one is not (expected)", () => {
    const out = sync.decideRow(
      {
        user_id: "u1",
        base_rev: 4,
        changed: {
          place_name: { base: "old", value: "Halifax" },
          country: { base: "Canada", value: "Canada NS" },
        },
      },
      { rev: 9, values: { place_name: "Halifax", country: "Canada" } }
    )
    assert.deepEqual(out.proposed, ["place_name"])
    assert.deepEqual(Object.keys(out.apply), ["country"])
    assert.deepEqual(out.conflicts, [])
  })

  it("a contested push and a delete propose nothing (edge)", () => {
    const contested = sync.decideRow(
      { user_id: "u1", base_rev: 4, changed: { place_name: { base: "old", value: "mine" } } },
      { rev: 9, values: { place_name: "theirs" } }
    )
    assert.deepEqual(contested.conflicts, ["place_name"])
    assert.deepEqual(contested.proposed, [])
    assert.deepEqual(
      sync.decideRow({ user_id: "u1", base_rev: 4, deleted: true }, { rev: 9, values: {} }).proposed,
      []
    )
    assert.deepEqual(
      sync.decideRow(
        { user_id: "u1", base_rev: 9, changed: { place_name: { base: "a", value: "b" } } },
        { rev: 9, deleted: true, values: {} }
      ).proposed,
      []
    )
    const informedDelete = sync.decideRow(
      { user_id: "u1", base_rev: 9, deleted: true },
      { rev: 9, values: {} }
    )
    assert.equal(informedDelete.outcome, sync.DELETE)
    assert.deepEqual(informedDelete.proposed, [])
  })

  it("the contester agreeing with the server value ends the contest (expected)", () => {
    const out = sync.decideConflictClose({
      versions: [{ field: "place_name", by: "jill", at: "t1", value: "Halifax mine" }],
      field: "place_name",
      by: "jill",
      at: "t2",
      serverValue: "Halifax",
    })
    // Latest proposal wins: jill has one standing version, not two.
    assert.deepEqual(out.versions, [
      { field: "place_name", by: "jill", at: "t2", value: "Halifax" },
    ])
    assert.equal(out.settled, true)
  })

  it("a third party's proposal leaves the other participant's disagreement standing (expected)", () => {
    const out = sync.decideConflictClose({
      versions: [{ field: "place_name", by: "jill", at: "t1", value: "Halifax mine" }],
      field: "place_name",
      by: "kelby",
      at: "t2",
      serverValue: "Halifax NS",
    })
    assert.equal(out.settled, false)
    assert.equal(out.versions.length, 2)
    // A tap is a proposal: kelby's write is recorded so the sheet can show it.
    assert.deepEqual(out.versions[1], {
      field: "place_name",
      by: "kelby",
      at: "t2",
      value: "Halifax NS",
    })
  })

  it("a scope owner overrides an outstanding disagreement (expected)", () => {
    const out = sync.decideConflictClose({
      versions: [{ field: "place_name", by: "jill", at: "t1", value: "Halifax mine" }],
      field: "place_name",
      by: "kelby",
      at: "t2",
      serverValue: "Halifax NS",
      ownerOverride: true,
    })
    assert.equal(out.settled, true)
  })

  it("leaves another field's versions alone and refuses to settle an unsigned row (edge)", () => {
    const other = { field: "country", by: "jill", at: "t0", value: "Canada" }
    const out = sync.decideConflictClose({
      versions: [other, { field: "place_name", by: "jill", at: "t1", value: "mine" }],
      field: "place_name",
      by: "jill",
      at: "t2",
      serverValue: "mine",
    })
    assert.deepEqual(out.versions[0], other)
    assert.equal(out.settled, true)

    // A proposal with no author signs nothing, so nothing is settled by it.
    const unsigned = sync.decideConflictClose({
      versions: [{ field: "place_name", by: "jill", at: "t1", value: "mine" }],
      field: "place_name",
      by: "  ",
      serverValue: "mine",
    })
    assert.equal(unsigned.versions.length, 1)
    assert.equal(unsigned.settled, false)
    // A row carrying no version of this field at all settles nothing either.
    assert.equal(
      sync.decideConflictClose({ versions: [], field: "f", by: "", serverValue: 1 }).settled,
      false
    )
  })

  it("reads the stored versions in every json shape and tolerates junk (edge)", () => {
    const stored = '[{"field":"place_name","by":"jill","at":"t1","value":"mine"}]'
    assert.equal(
      sync.decideConflictClose({
        versions: stored,
        field: "place_name",
        by: "jill",
        at: "t2",
        serverValue: "mine",
      }).settled,
      true
    )
    const out = sync.decideConflictClose({
      versions: [null, { by: "  " }],
      field: "place_name",
      by: "jill",
      at: "t2",
      serverValue: "mine",
    })
    assert.equal(out.settled, true)
    assert.equal(out.versions.length, 3)
    assert.equal(sync.decideConflictClose(null).settled, false)
  })

  it("contestedWithout drops the settled names in every stored json shape (edge)", () => {
    assert.deepEqual(sync.contestedWithout(["b", "a"], ["a"]), ["b"])
    assert.deepEqual(sync.contestedWithout('["a","b"]', ["b", "", null]), ["a"])
    assert.deepEqual(sync.contestedWithout(["a"], ["a"]), [])
    assert.deepEqual(sync.contestedWithout(null, ["a"]), [])
    assert.deepEqual(sync.contestedWithout(["a"], null), ["a"])
    const bytes = [...'["a","b"]'].map((c) => c.charCodeAt(0))
    assert.deepEqual(sync.contestedWithout(bytes, ["a"]), ["b"])
  })

  it("resolutionNote names the author and the rev, and refuses no author (error)", () => {
    assert.equal(sync.resolutionNote({ by: "u1", rev: 7 }), "settled by u1 at rev 7")
    // No second copy of the time: the conflicts row carries `updated`.
    assert.ok(sync.resolutionNote({ by: "u1", rev: 7 }).indexOf("T") < 0)
    assert.equal(sync.resolutionNote({ by: "  ", rev: 7 }), "")
    assert.equal(sync.resolutionNote({ by: "u1", rev: "junk" }), "settled by u1 at rev 0")
    assert.equal(sync.resolutionNote(null), "")
    assert.ok(sync.resolutionNote({ by: "u".repeat(400), rev: 7 }).length <= 200)
  })
})
