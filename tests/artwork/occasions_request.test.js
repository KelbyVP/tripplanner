/**
 * Occasion after-save artwork enqueue. Unique per event, not per kind.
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
const promptLib = require(join(root, "pb/pb_hooks/pipeline/artwork.js"))
const lib = require(join(root, "pb/pb_hooks/pipeline/enqueue.js"))

const spec = catalog.ARTWORK_OF.occasions

function breakfast(over) {
  return {
    id: "occ1",
    day: "day4",
    start: "08:00",
    label: "Breakfast",
    kind: "other",
    exposure: "indoor",
    dress_code: "casual",
    scope: "scope1",
    created_by: "user1",
    ...(over || {}),
  }
}

function keyOf(row) {
  return promptLib.subjectKey("occasions", row, spec)
}

function liveRow(over) {
  return {
    id: "art1",
    subject_key: keyOf(breakfast()),
    role: "postcard",
    status: "published",
    ...(over || {}),
  }
}

describe("ARTWORK_OF.occasions", () => {
  it("uses the hero style and a unique-per-event key (expected)", () => {
    assert.equal(spec.style, "journal-watercolour")
    assert.deepEqual(spec.roles, ["postcard"])
    assert.deepEqual(spec.subjectKey, ["day", "start", "label"])
    assert.ok(spec.facts.includes("label"))
    assert.equal(spec.facts.includes("kind"), false)
  })
})

describe("shouldRequestOccasionArtwork", () => {
  it("no live art requests a thin postcard body (expected)", () => {
    const occ = breakfast()
    assert.equal(lib.shouldRequestOccasionArtwork(occ, spec, []), true)
    const body = lib.thinCreateBody(occ)
    assert.deepEqual(body, {
      subject_collection: "occasions",
      subject_id: "occ1",
      role: "postcard",
      scope: "scope1",
      created_by: "user1",
    })
    assert.equal("prompt" in body, false)
    assert.equal("subject_key" in body, false)
    assert.equal("status" in body, false)
  })

  it("two breakfasts on different days get different keys (expected)", () => {
    const a = breakfast({ id: "occ1", day: "day4" })
    const b = breakfast({ id: "occ2", day: "day5" })
    assert.equal(promptLib.getUniqueID(a), "occ1")
    assert.equal(promptLib.getUniqueID(b), "occ2")
    assert.equal(keyOf(a), "occasions:day4/08-00/breakfast")
    assert.equal(keyOf(b), "occasions:day5/08-00/breakfast")
    assert.notEqual(keyOf(a), keyOf(b))
    assert.equal(lib.shouldRequestOccasionArtwork(a, spec, []), true)
    assert.equal(lib.shouldRequestOccasionArtwork(b, spec, []), true)
    const afterA = [liveRow({ subject_key: keyOf(a), status: "requested" })]
    assert.equal(lib.shouldRequestOccasionArtwork(a, spec, afterA), false)
    assert.equal(lib.shouldRequestOccasionArtwork(b, spec, afterA), true)
  })

  it("two events of the same kind on one day stay unique (edge)", () => {
    const first = breakfast({
      id: "occ-a",
      label: "Dinner onboard",
      kind: "dinner",
      start: "18:30",
    })
    const second = breakfast({
      id: "occ-b",
      label: "Captain's dinner",
      kind: "dinner",
      start: "19:00",
    })
    assert.notEqual(keyOf(first), keyOf(second))
    assert.equal(lib.shouldRequestOccasionArtwork(first, spec, []), true)
    assert.equal(lib.shouldRequestOccasionArtwork(second, spec, []), true)
  })

  it("live published or requested for the same key is a skip (expected)", () => {
    const occ = breakfast()
    assert.equal(
      lib.shouldRequestOccasionArtwork(occ, spec, [liveRow({ status: "published" })]),
      false
    )
    assert.equal(
      lib.shouldRequestOccasionArtwork(occ, spec, [liveRow({ status: "requested" })]),
      false
    )
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "generating" })], keyOf(occ), "postcard"), true)
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "failed" })], keyOf(occ), "postcard"), false)
  })

  it("a label change is a new content key (expected)", () => {
    const prev = breakfast()
    const renamed = breakfast({ label: "Late breakfast" })
    assert.equal(promptLib.getUniqueID(prev), promptLib.getUniqueID(renamed))
    assert.notEqual(keyOf(prev), keyOf(renamed))
    assert.equal(keyOf(renamed), "occasions:day4/08-00/late-breakfast")
    const live = [liveRow({ subject_key: keyOf(prev), status: "published" })]
    assert.equal(lib.shouldRequestOccasionArtwork(renamed, spec, live, prev), true)
    assert.equal(
      lib.shouldRequestOccasionArtwork(breakfast({ dress_code: "smart" }), spec, [], prev),
      false
    )
  })

  it("two occasions with the same day start and label keep distinct ids (expected)", () => {
    const a = breakfast({
      id: "occ-pool-1",
      day: "day-sea",
      start: "10:00",
      label: "Pool / open deck",
      kind: "pool",
    })
    const b = breakfast({
      id: "occ-pool-2",
      day: "day-sea",
      start: "10:00",
      label: "Pool / open deck",
      kind: "pool",
    })
    assert.notEqual(promptLib.getUniqueID(a), promptLib.getUniqueID(b))
    assert.equal(keyOf(a), "occasions:day-sea/10-00/pool-open-deck")
    assert.equal(keyOf(b), keyOf(a))
    assert.equal(lib.shouldRequestOccasionArtwork(a, spec, []), true)
    const afterA = [liveRow({ subject_key: keyOf(a), status: "requested" })]
    assert.equal(lib.shouldRequestOccasionArtwork(b, spec, afterA), false)
  })

  it("missing spec or missing id does not request and does not throw (error)", () => {
    const occ = breakfast()
    assert.doesNotThrow(() => lib.shouldRequestOccasionArtwork(occ, undefined, []))
    assert.equal(lib.shouldRequestOccasionArtwork(occ, undefined, []), false)
    assert.equal(lib.shouldRequestOccasionArtwork(occ, null, []), false)
    assert.equal(lib.shouldRequestOccasionArtwork(occ, {}, []), false)
    assert.equal(lib.shouldRequestOccasionArtwork(undefined, spec, []), false)
    assert.equal(lib.shouldRequestOccasionArtwork({ day: "day4" }, spec, []), false)
    assert.equal(lib.thinCreateBody(undefined).subject_id, "")
    assert.equal(lib.liveDuplicateExists(undefined, keyOf(occ), "postcard"), false)
  })

  it("relation-shaped day id still builds a stable key (edge)", () => {
    const occ = breakfast({ day: { id: "day4xyz" } })
    const row = lib.occasionFromRecord(occ)
    assert.equal(row.day, "day4xyz")
    assert.equal(keyOf(row), "occasions:day4xyz/08-00/breakfast")
  })
})

describe("enqueue hook source", () => {
  it("enqueues on after-success and does not run the worker", () => {
    const hook = readFileSync(join(root, "pb/pb_hooks/enqueue.pb.js"), "utf8")
    assert.match(hook, /onRecordAfterCreateSuccess/)
    assert.match(hook, /onRecordAfterUpdateSuccess/)
    assert.match(hook, /pipeline\/enqueue\.js/)
    assert.doesNotMatch(hook, /AFTER_WRITE/)
    assert.doesNotMatch(hook, /onRecordCreateRequest/)
    assert.doesNotMatch(hook, /artwork-worker/)
    assert.doesNotMatch(hook, /status:\s*["']approved["']/)
  })
})
