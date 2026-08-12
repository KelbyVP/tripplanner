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

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const util = require(join(root, "pb/pb_hooks/reminders_util.js"))
const evalLib = require(join(root, "pb/pb_hooks/reminders_eval_lib.js"))

describe("brief03 pr3 wire", () => {
  it("FCM helpers default to generic privacy string", () => {
    assert.equal(FCM_GENERIC_COPY, "Something needs your attention")
    const fcmSrc = readFileSync(join(root, "tools/fcm-send.mjs"), "utf8")
    const deliverSrc = readFileSync(join(root, "tools/deliver-notices.mjs"), "utf8")
    const finishSrc = readFileSync(join(root, "tools/finish-fcm.mjs"), "utf8")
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

  it("clears stale authority/detail/pack_version when absent on rewrite", () => {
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
    assert.equal(sets.authority, "")
    assert.equal(sets.pack_version, "")
    assert.equal(sets.detail, "")
  })
})
