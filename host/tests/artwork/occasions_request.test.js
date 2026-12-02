/**
 * Occasion after-save artwork enqueue. Unique per event, not per kind.
 *
 * Same engine as days, same call shape, one different catalog row - which is
 * the whole point of invariant I3. occasions_artwork_lib.js was 179 of its 221
 * lines identical to the days copy; it is gone, and every assertion below is
 * unchanged.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { existsSync } from "node:fs"

import { libFor } from "./engine_adapter.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const catalog = require(join(root, "host/pb_hooks/catalog.js"))
const promptLib = require(join(root, "host/pb_hooks/assets/artwork_prompt_lib.js"))
const lib = libFor("occasions")

const spec = catalog.ARTWORK_OF.occasions

function breakfast(over) {
  return {
    id: "occ1",
    day: "day4",
    // The parent day's date, merged in by spec.parent.merge before the key is
    // built. It is part of the key since TDD step 2.7 (gap C40).
    date: "2026-09-28",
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
    assert.deepEqual(spec.subjectKey, ["date", "start", "label"])
    assert.ok(spec.facts.includes("label"))
    assert.equal(spec.facts.includes("kind"), false)
  })
})

describe("shouldRequestOccasionArtwork", () => {
  it("no live art requests a thin postcard body (expected)", () => {
    const occ = breakfast()
    assert.equal(lib.shouldRequest(occ, spec, []), true)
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
    const a = breakfast({ id: "occ1", day: "day4", date: "2026-09-28" })
    const b = breakfast({ id: "occ2", day: "day5", date: "2026-09-29" })
    assert.equal(promptLib.getUniqueID(a), "occ1")
    assert.equal(promptLib.getUniqueID(b), "occ2")
    // The key is content since step 2.7, so it is the DATE that separates
    // these two, not the record id.
    assert.equal(keyOf(a), "occasions:2026-09-28/08-00/breakfast")
    assert.equal(keyOf(b), "occasions:2026-09-29/08-00/breakfast")
    assert.notEqual(keyOf(a), keyOf(b))
    assert.equal(lib.shouldRequest(a, spec, []), true)
    assert.equal(lib.shouldRequest(b, spec, []), true)
    const afterA = [liveRow({ subject_key: keyOf(a), status: "requested" })]
    assert.equal(lib.shouldRequest(a, spec, afterA), false)
    assert.equal(lib.shouldRequest(b, spec, afterA), true)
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
    assert.equal(lib.shouldRequest(first, spec, []), true)
    assert.equal(lib.shouldRequest(second, spec, []), true)
  })

  it("live published or requested for the same key is a skip (expected)", () => {
    const occ = breakfast()
    assert.equal(
      lib.shouldRequest(occ, spec, [liveRow({ status: "published" })]),
      false
    )
    assert.equal(
      lib.shouldRequest(occ, spec, [liveRow({ status: "requested" })]),
      false
    )
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "generating" })], keyOf(occ), "postcard"), true)
    assert.equal(lib.liveDuplicateExists([liveRow({ status: "failed" })], keyOf(occ), "postcard"), false)
  })

  it("a rename moves the key; an unrelated edit does not (expected)", () => {
    // The accepted cost of the content key (step 2.7). Renaming an event moves
    // its plate, because the label is part of what the plate depicts. It was
    // already re-derived on a rename - `dirtyOn` has always named `label` - so
    // what changes is that the old plate is orphaned rather than superseded,
    // and in exchange the key survives a re-seed and can be computed offline.
    const prev = breakfast()
    const renamed = breakfast({ label: "Late breakfast" })
    assert.equal(promptLib.getUniqueID(prev), promptLib.getUniqueID(renamed))
    assert.notEqual(keyOf(prev), keyOf(renamed))
    // An edit to something the key does not name leaves the plate alone.
    const restyled = breakfast({ dress_code: "smart" })
    assert.equal(keyOf(restyled), keyOf(prev))
    const live = [liveRow({ subject_key: keyOf(prev), status: "published" })]
    assert.equal(lib.shouldRequest(restyled, spec, live, prev), false)
    assert.equal(lib.shouldRequest(restyled, spec, [], prev), false)
  })

  it("two rows identical in day, start and label share one plate (boundary)", () => {
    // Named, not discovered. A content key merges two rows that differ only by
    // record id, and the pair below is exactly that. It is not reachable from
    // the seed: `timeline_lib.occasionDraftKey` is dayId|kind|start, so a
    // second "Pool / open deck" at 10:00 on one sea day is an upsert of the
    // first, never a second row. If a hand-written pair ever does appear, one
    // plate for two identical events is the right answer anyway.
    const a = breakfast({
      id: "occ-pool-1",
      day: "day-sea",
      date: "2026-09-27",
      start: "10:00",
      label: "Pool / open deck",
      kind: "pool",
    })
    const b = breakfast({
      id: "occ-pool-2",
      day: "day-sea",
      date: "2026-09-27",
      start: "10:00",
      label: "Pool / open deck",
      kind: "pool",
    })
    assert.notEqual(promptLib.getUniqueID(a), promptLib.getUniqueID(b))
    assert.equal(keyOf(a), "occasions:2026-09-27/10-00/pool-open-deck")
    assert.equal(keyOf(a), keyOf(b))
    assert.equal(lib.shouldRequest(a, spec, []), true)
    // The second row finds the first row's request live and skips it.
    const live = [liveRow({ subject_key: keyOf(a), status: "requested" })]
    assert.equal(lib.shouldRequest(b, spec, live), false)
  })

  it("missing spec or missing id does not request and does not throw (error)", () => {
    const occ = breakfast()
    assert.doesNotThrow(() => lib.shouldRequest(occ, undefined, []))
    assert.equal(lib.shouldRequest(occ, undefined, []), false)
    assert.equal(lib.shouldRequest(occ, null, []), false)
    assert.equal(lib.shouldRequest(occ, {}, []), false)
    assert.equal(lib.shouldRequest(undefined, spec, []), false)
    assert.equal(lib.shouldRequest({ day: "day4" }, spec, []), false)
    assert.equal(lib.thinCreateBody(undefined).subject_id, "")
    assert.equal(lib.liveDuplicateExists(undefined, keyOf(occ), "postcard"), false)
  })

  it("relation-shaped day id still builds a stable key (edge)", () => {
    const occ = breakfast({ day: { id: "day4xyz" } })
    const row = lib.project(occ)
    assert.equal(row.day, "day4xyz")
    // The relation is flattened for the prompt; the key never reads it.
    assert.equal(keyOf(breakfast()), "occasions:2026-09-28/08-00/breakfast")
  })
})

/**
 * The four pieces that used to justify a second enqueue library, as data.
 *
 * loadDayRow, getUniqueID, enrichOccasionFromDay and contextFromOccasion were
 * the entire difference between the two artwork libraries. Each one is a slot
 * on this catalog row now, so the difference between a day and an occasion is
 * a table entry rather than a file.
 */
describe("the occasions-only pieces are ARTWORK_OF data (I3)", () => {
  it("names its own key, dirty set, parent, and context (expected)", () => {
    // getUniqueID -> resolve.valueOf(row, "id"), for every subject. The key
    // itself stopped being the id in step 2.7; buildFacts still copies `id`
    // onto every merged row, which is a no-op wherever no key names it.
    assert.deepEqual(spec.subjectKey, ["date", "start", "label"])
    // The subject re-enqueues on what moves the event, not on its facts.
    assert.deepEqual(spec.dirtyOn, ["day", "start", "label"])
    assert.notDeepEqual(spec.dirtyOn, spec.facts)
    // loadDayRow + enrichOccasionFromDay -> spec.parent + load.mergeParent.
    assert.equal(spec.parent.collection, "days")
    assert.equal(spec.parent.field, "day")
    assert.equal(spec.parent.onMissing, "open")
    assert.deepEqual(spec.parent.merge, ["place_name", "country", "date", "trip"])
    // contextFromOccasion -> contextFromSubject(row, spec).
    assert.equal(spec.context.timeOfDay, "start")
    assert.equal(spec.context.place, true)
    assert.match(spec.composition, /that event filling the frame/)
    // A day is the same engine with none of the four.
    assert.equal(catalog.ARTWORK_OF.days.parent, null)
    assert.equal(catalog.ARTWORK_OF.days.context.place, false)
  })

  it("the per-subject hook files are gone, not merely unused (expected)", () => {
    for (const name of ["occasions_artwork.pb.js", "occasions_artwork_lib.js"]) {
      assert.equal(
        existsSync(join(root, "host/pb_hooks", name)),
        false,
        name + " is back beside the engine that replaced it"
      )
    }
  })
})
