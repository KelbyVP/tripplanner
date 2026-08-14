/**
 * Days after-save artwork enqueue. Cache hits are skips.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { readFileSync } from "node:fs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))
const promptLib = require(join(root, "pb/pb_hooks/artwork_prompt_lib.js"))
const lib = require(join(root, "pb/pb_hooks/days_artwork_lib.js"))

const spec = catalog.ARTWORK_OF.days

function halifax(over) {
  return {
    id: "day4",
    port_name: "Halifax",
    country: "Canada",
    kind: "port",
    date: "2026-09-29",
    scope: "scope1",
    created_by: "user1",
    ...(over || {}),
  }
}

function keyOf(day) {
  return promptLib.subjectKey("days", day, spec)
}

function liveRow(over) {
  return {
    id: "art1",
    subject_key: keyOf(halifax()),
    role: "postcard",
    status: "published",
    ...(over || {}),
  }
}

describe("shouldRequestDayArtwork", () => {
  it("no live art requests a thin postcard body (expected)", () => {
    const day = halifax()
    assert.equal(lib.shouldRequestDayArtwork(day, spec, []), true)
    const body = lib.thinCreateBody(day)
    assert.deepEqual(body, {
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
      scope: "scope1",
      created_by: "user1",
    })
    assert.deepEqual(Object.keys(body).sort(), [
      "created_by",
      "role",
      "scope",
      "subject_collection",
      "subject_id",
    ])
    assert.equal("prompt" in body, false)
    assert.equal("subject_key" in body, false)
    assert.equal("status" in body, false)
  })

  it("live published or requested for the same key is a skip (expected)", () => {
    const day = halifax()
    const key = keyOf(day)
    assert.equal(
      lib.shouldRequestDayArtwork(day, spec, [liveRow({ status: "published" })]),
      false
    )
    assert.equal(
      lib.shouldRequestDayArtwork(day, spec, [liveRow({ status: "requested" })]),
      false
    )
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "generating" })], key, "postcard"), true)
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "review" })], key, "postcard"), true)
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "approved" })], key, "postcard"), true)
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "failed" })], key, "postcard"), false)
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "rejected" })], key, "postcard"), false)
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "superseded" })], key, "postcard"), false)
    assert.equal(
      lib.liveDuplicateExists(
        [liveRow({ subject_key: "days:portugal/ponta-delgada", status: "published" })],
        key,
        "postcard"
      ),
      false
    )
  })

  it("empty-country sea day uses days:/port slug and still requests (expected)", () => {
    const crossing = halifax({
      id: "day5",
      country: "",
      port_name: "Atlantic crossing",
      kind: "sea",
      date: "2026-09-30",
    })
    const atlantic = halifax({
      id: "day2",
      country: "",
      port_name: "Atlantic",
      kind: "sea",
      date: "2026-09-27",
    })
    assert.equal(keyOf(crossing), "days:/atlantic-crossing")
    assert.equal(keyOf(atlantic), "days:/atlantic")
    assert.notEqual(keyOf(crossing), keyOf(atlantic))
    assert.notEqual(keyOf(crossing), keyOf(halifax()))
    assert.equal(lib.shouldRequestDayArtwork(crossing, spec, []), true)
    assert.equal(lib.shouldRequestDayArtwork(atlantic, spec, []), true)
    const secondCrossing = halifax({
      id: "day6",
      country: "",
      port_name: "Atlantic crossing",
      kind: "sea",
      date: "2026-10-01",
    })
    assert.equal(keyOf(secondCrossing), keyOf(crossing))
    const after = [liveRow({ subject_key: keyOf(crossing), status: "requested" })]
    assert.equal(lib.shouldRequestDayArtwork(secondCrossing, spec, after), false)
    const body = lib.thinCreateBody(crossing)
    assert.equal(body.subject_collection, "days")
    assert.equal(body.subject_id, "day5")
    assert.equal("subject_key" in body, false)
  })

  it("two days with the same country and port_name share one key (edge)", () => {
    const first = halifax({ id: "day4" })
    const second = halifax({ id: "day5", kind: "sea", date: "2026-09-30" })
    assert.equal(keyOf(first), keyOf(second))
    assert.equal(keyOf(first), "days:canada/halifax")
    assert.equal(lib.shouldRequestDayArtwork(first, spec, []), true)
    const afterFirst = [liveRow({ subject_key: keyOf(first), status: "requested" })]
    assert.equal(lib.shouldRequestDayArtwork(second, spec, afterFirst), false)
  })

  it("port_name or country change on update requests a new key (edge)", () => {
    const prev = halifax()
    const next = halifax({ country: "Portugal", port_name: "Ponta Delgada" })
    assert.notEqual(keyOf(prev), keyOf(next))
    const live = [liveRow({ subject_key: keyOf(prev), status: "published" })]
    assert.equal(lib.shouldRequestDayArtwork(next, spec, live, prev), true)
    assert.equal(
      lib.shouldRequestDayArtwork(halifax({ notes: "edited" }), spec, [], prev),
      false
    )
    const countryOnly = halifax({ country: "Portugal" })
    assert.equal(lib.shouldRequestDayArtwork(countryOnly, spec, [], prev), true)
  })

  it("missing or unknown spec does not request and does not throw (error)", () => {
    const day = halifax()
    assert.doesNotThrow(() => lib.shouldRequestDayArtwork(day, undefined, []))
    assert.doesNotThrow(() => lib.shouldRequestDayArtwork(day, null, []))
    assert.equal(lib.shouldRequestDayArtwork(day, undefined, []), false)
    assert.equal(lib.shouldRequestDayArtwork(day, null, []), false)
    assert.equal(lib.shouldRequestDayArtwork(day, {}, []), false)
    assert.equal(lib.shouldRequestDayArtwork(day, { roles: ["banner"] }, []), false)
  })

  it("empty days list or missing day id does not request and does not throw (boundary)", () => {
    assert.doesNotThrow(() => lib.shouldRequestDayArtwork(undefined, spec, []))
    assert.doesNotThrow(() => lib.shouldRequestDayArtwork(null, spec, []))
    assert.doesNotThrow(() => lib.liveDuplicateExists(undefined, "days:canada/halifax", "postcard"))
    assert.doesNotThrow(() => lib.thinCreateBody(undefined))
    assert.equal(lib.shouldRequestDayArtwork(undefined, spec, []), false)
    assert.equal(lib.shouldRequestDayArtwork(null, spec, []), false)
    assert.equal(
      lib.shouldRequestDayArtwork(
        { country: "Canada", port_name: "Halifax" },
        spec,
        []
      ),
      false
    )
    assert.equal(lib.shouldRequestDayArtwork({ id: "" }, spec, []), false)
    const created = []
    const days = []
    for (let i = 0; i < days.length; i++) {
      if (lib.shouldRequestDayArtwork(days[i], spec, [])) {
        created.push(lib.thinCreateBody(days[i]))
      }
    }
    assert.deepEqual(created, [])
    assert.equal(lib.liveDuplicateExists(undefined, "days:canada/halifax", "postcard"), false)
    assert.equal(lib.liveDuplicateExists([], "days:canada/halifax", "postcard"), false)
  })
})

describe("days_artwork hook source", () => {
  it("enqueues on after-success and does not run the worker", () => {
    const hook = readFileSync(join(root, "pb/pb_hooks/days_artwork.pb.js"), "utf8")
    assert.match(hook, /onRecordAfterCreateSuccess/)
    assert.match(hook, /onRecordAfterUpdateSuccess/)
    assert.match(hook, /artwork_prompt_lib\.js/)
    assert.match(hook, /catalog\.js/)
    assert.doesNotMatch(hook, /AFTER_WRITE/)
    assert.doesNotMatch(hook, /onRecordCreateRequest/)
    assert.doesNotMatch(hook, /onRecordUpdateRequest/)
    assert.doesNotMatch(hook, /artwork-worker/)
    assert.doesNotMatch(hook, /status:\s*["']approved["']/)
  })
})
