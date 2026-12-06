/**
 * Brief 03 PR3: stamp gate, FCM generic copy, applyNotice metadata.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { readFileSync } from "node:fs"
import { FCM_GENERIC_COPY } from "../../tools/fcm-send.mjs"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const util = require(join(root, "host/pb_hooks/reminders_util.js"))
const evalLib = require(join(root, "host/pb_hooks/reminders/reminders_eval_lib.js"))
const evalWired = require(join(root, "host/pb_hooks/reminders_eval_io.js"))

describe("brief03 pr3 wire", () => {
  it("FCM helpers default to generic privacy string", () => {
    assert.equal(FCM_GENERIC_COPY, "Something needs your attention")
    const fcmSrc = readFileSync(join(root, "host/tools/fcm-send.mjs"), "utf8")
    const deliverSrc = readFileSync(join(root, "host/tools/deliver-notices.mjs"), "utf8")
    const finishSrc = readFileSync(join(root, "host/tools/finish-fcm.mjs"), "utf8")
    const readme = readFileSync(join(root, "README.md"), "utf8")
    assert.match(fcmSrc, /Something needs your attention/)
    assert.match(readme, /Something needs your attention/)
    for (const src of [fcmSrc, deliverSrc, finishSrc]) {
      assert.match(src, /FCM_GENERIC_COPY/)
      assert.doesNotMatch(src, /A document needs attention/)
    }
    // Payload construction must stay free of nationality / country codes.
    assert.doesNotMatch(fcmSrc, /nationality/i)
    assert.doesNotMatch(deliverSrc, /nationality/i)
    const dataBlock = fcmSrc.slice(fcmSrc.indexOf("data:"), fcmSrc.indexOf("android:"))
    assert.match(dataBlock, /kind:\s*"reminder"/)
    assert.doesNotMatch(dataBlock, /nationality|passport|expires/i)
  })

  it("applyNoticeToRecord sets authority pack_version detail when present", () => {
    const sets = {}
    const rec = {
      set(k, v) {
        sets[k] = v
      },
    }
    evalLib.applyNoticeToRecord(rec, {
      title: "ETA",
      module: "entry",
      source: "entry",
      concern_key: "entry:t:r:c:tr",
      fire_date: "2026-08-01",
      deadline: "2026-09-01",
      remediation_days: 1,
      buffer_days: 2,
      offset_days: 0,
      traveler_id: "tr",
      document_id: "d1",
      trip_id: "trip1",
      authority: "check",
      pack_version: "2026.08.1",
      detail: "Checklist only",
    })
    assert.equal(sets.source, "entry")
    assert.equal(sets.concern_key, "entry:t:r:c:tr")
    assert.equal(sets.authority, "check")
    assert.equal(sets.pack_version, "2026.08.1")
    assert.equal(sets.detail, "Checklist only")
    assert.equal(sets.state, "due")
  })

  it("stamp gate: trip watch: stamps; entry: does not", () => {
    assert.equal(
      util.shouldStampDocumentOnConfirm("watch:d1:365"),
      true,
      "source=trip concern_key=watch:d1:365 must stamp"
    )
    assert.equal(
      util.shouldStampDocumentOnConfirm("entry:trip1:schengen:eta:trav1"),
      false,
      "source=entry must not stamp"
    )
  })

  it("clears stale authority/detail/pack_version with null (not empty string)", () => {
    const sets = {}
    const rec = {
      set(k, v) {
        sets[k] = v
      },
    }
    evalLib.applyNoticeToRecord(rec, {
      title: "plain",
      module: "documents",
      source: "watch",
      concern_key: "watch:d1:365",
      fire_date: "2026-08-01",
      deadline: "2026-09-01",
      remediation_days: 1,
      buffer_days: 2,
      offset_days: 0,
    })
    // SelectField authority must not be "" (invalid value); null clears.
    assert.equal(sets.authority, null)
    assert.equal(sets.pack_version, null)
    assert.equal(sets.detail, null)
    assert.notEqual(sets.authority, "")
  })

  it("FCM notification text does not read a caller title or body", () => {
    const fcmSrc = readFileSync(join(root, "host/tools/fcm-send.mjs"), "utf8")
    const deliverSrc = readFileSync(join(root, "host/tools/deliver-notices.mjs"), "utf8")
    assert.match(fcmSrc, /function notificationText\(\)/)
    assert.doesNotMatch(fcmSrc, /title\s*\|\|\s*FCM_GENERIC_COPY/)
    assert.doesNotMatch(fcmSrc, /body\s*\|\|\s*FCM_GENERIC_COPY/)
    assert.equal(FCM_GENERIC_COPY, "Something needs your attention")
    assert.match(deliverSrc, /title:\s*FCM_GENERIC_COPY/)
    assert.match(deliverSrc, /body:\s*FCM_GENERIC_COPY/)
  })

  it("upsertTask recovers from unique/constraint create race via re-fetch update", () => {
    const prevRecord = globalThis.Record
    globalThis.Record = function Record() {
      this._fields = {}
      this.set = function (k, v) {
        this._fields[k] = v
      }
      this.get = function (k) {
        return this._fields[k]
      }
    }
    let saveCalls = 0
    let filterCalls = 0
    const raced = {
      _state: "due",
      _fields: {},
      get(k) {
        if (k === "state") return this._state
        return this._fields[k]
      },
      set(k, v) {
        this._fields[k] = v
      },
    }
    const app = {
      findCollectionByNameOrId() {
        return { name: "tasks" }
      },
      // upsertTask pre-checks author membership before any I/O now.
      findRecordById(col, id) {
        if (col === "scopes") {
          return { id, get: (k) => (k === "members" ? ["user1"] : undefined) }
        }
        throw new Error("missing " + col + "/" + id)
      },
      findRecordsByFilter() {
        filterCalls++
        // First lookup: miss (create path). Second: race winner exists.
        if (filterCalls === 1) {
          return []
        }
        return [raced]
      },
      save(rec) {
        saveCalls++
        if (saveCalls === 1) {
          throw new Error("UNIQUE constraint failed: tasks.concern_key")
        }
        return rec
      },
    }
    try {
      const out = evalWired.upsertTask(
        app,
        {
          title: "plain",
          module: "documents",
          source: "watch",
          concern_key: "watch:race:30",
          fire_date: "2026-08-01",
          deadline: "2026-09-01",
          remediation_days: 1,
          buffer_days: 0,
          offset_days: 30,
          scope_id: "scope1",
          created_by: "user1",
        },
        { asId: (x) => (x == null ? "" : String(x)) }
      )
      assert.equal(out, raced)
      assert.ok(saveCalls >= 2, "create fail then update save")
      assert.equal(filterCalls, 2)
      assert.equal(raced._fields.title, "plain")
      assert.equal(raced._fields.authority, null)
    } finally {
      if (prevRecord === undefined) delete globalThis.Record
      else globalThis.Record = prevRecord
    }
  })
})
