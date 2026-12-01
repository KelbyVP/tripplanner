/**
 * S26: the notice-to-task field map existed twice, fifteen fields each, and
 * nothing compared them.
 *
 * `reminders_lib.noticeToTaskFields` is what the Node seed and the SDK write
 * with; `reminders_eval_lib.applyNoticeToRecord` is what the wired hook writes
 * with. They could drift so that the tests passed while production wrote a
 * different set of fields - the same shape as the caption autodate defect, one
 * layer out.
 *
 * There is one map now. These tests hold the two callers to it: the behaviour
 * pair, and a structural check that the hook side names no field of its own.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const rem = require(join(root, "host/pb_hooks/reminders/reminders_lib.js"))
const evalLib = require(join(root, "host/pb_hooks/reminders/reminders_eval_lib.js"))

/** A record stand-in that records what was set, in order. */
function fakeRecord() {
  const sets = {}
  const order = []
  return {
    sets,
    order,
    set(key, value) {
      sets[key] = value
      order.push(key)
    },
  }
}

const FULL_NOTICE = {
  title: "Passport validity for this sailing",
  module: "documents",
  source: "entry",
  concern_key: "entry:t1:schengen:passport_beyond_exit:tr1",
  fire_date: "2026-08-01",
  deadline: "2026-09-12",
  remediation_days: 42,
  buffer_days: 14,
  offset_days: 180,
  authority: "check",
  pack_version: "2026.08.1",
  detail: "Carry a valid passport.",
  traveler_id: "tr1",
  document_id: "doc1",
  trip_id: "trip1",
}

/** The map, with the keys a record write skips because they are undefined. */
function expectedSets(notice) {
  const fields = rem.noticeToTaskFields(notice)
  const out = {}
  for (const key of Object.keys(fields)) {
    if (fields[key] !== undefined) out[key] = fields[key]
  }
  return out
}

describe("one notice-to-task map (S26)", () => {
  it("writes the same fields as the seed map for a full notice (expected)", () => {
    const rec = fakeRecord()
    evalLib.applyNoticeToRecord(rec, FULL_NOTICE)
    assert.deepEqual(rec.sets, expectedSets(FULL_NOTICE))
  })

  it("writes the same fields for a bare notice (edge)", () => {
    const bare = { concern_key: "watch:doc1:180", fire_date: "2026-08-01" }
    const rec = fakeRecord()
    evalLib.applyNoticeToRecord(rec, bare)
    assert.deepEqual(rec.sets, expectedSets(bare))
    // The three relations are absent rather than written empty: a relation set
    // to "" is a write, and PocketBase would reject it.
    for (const key of ["traveler", "document", "trip"]) {
      assert.equal(Object.prototype.hasOwnProperty.call(rec.sets, key), false)
    }
  })

  it("clears stale select and text meta with null, never empty string (edge)", () => {
    const rec = fakeRecord()
    evalLib.applyNoticeToRecord(rec, {
      concern_key: "watch:doc1:180",
      fire_date: "2026-08-01",
      authority: "",
      pack_version: "",
      detail: "",
    })
    assert.equal(rec.sets.authority, null)
    assert.equal(rec.sets.pack_version, null)
    assert.equal(rec.sets.detail, null)
  })

  it("still sets state due and never sets status (expected)", () => {
    const rec = fakeRecord()
    evalLib.applyNoticeToRecord(rec, FULL_NOTICE)
    assert.equal(rec.sets.state, "due")
    // status is derived by the tasks hook from state; writing it here would be
    // a second author of the same value.
    assert.equal(Object.prototype.hasOwnProperty.call(rec.sets, "status"), false)
  })

  it("names no field of its own on the hook side (expected)", () => {
    const source = readFileSync(
      join(root, "host/pb_hooks/reminders/reminders_eval_lib.js"),
      "utf8"
    )
    const body = source.slice(
      source.indexOf("function applyNoticeToRecord"),
      source.indexOf("function assembleNotices")
    )
    const named = body.match(/\.set\(\s*"/g) || []
    assert.deepEqual(
      named,
      [],
      "applyNoticeToRecord names a task field itself; the map is " +
        "reminders_lib.noticeToTaskFields and this side only applies it"
    )
  })

  it("covers every field the task collection can take (boundary)", () => {
    const fields = rem.noticeToTaskFields(FULL_NOTICE)
    assert.equal(Object.keys(fields).length, 17)
    for (const key of Object.keys(fields)) {
      assert.notEqual(fields[key], undefined, key)
    }
  })
})
