/**
 * Days after-save artwork enqueue. Cache hits are skips.
 *
 * Every assertion below used to run against days_artwork_lib.js. That file is
 * gone (invariant I3); the assertions are unchanged and now answer from
 * pb_hooks/pipeline/ through the adapter. The tail of this file is the
 * structural half: the guards that stop a per-subject enqueue library from
 * coming back.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { readFileSync, readdirSync } from "node:fs"

import { libFor } from "./engine_adapter.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")
const catalog = require(join(root, "host/pb_hooks/catalog.js"))
const promptLib = require(join(root, "host/pb_hooks/assets/artwork_prompt_lib.js"))
const lib = libFor("days")

const spec = catalog.ARTWORK_OF.days

function halifax(over) {
  return {
    id: "day4",
    place_name: "Halifax",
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
    assert.equal(lib.shouldRequest(day, spec, []), true)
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
      lib.shouldRequest(day, spec, [liveRow({ status: "published" })]),
      false
    )
    assert.equal(
      lib.shouldRequest(day, spec, [liveRow({ status: "requested" })]),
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
      place_name: "Atlantic crossing",
      kind: "sea",
      date: "2026-09-30",
    })
    const atlantic = halifax({
      id: "day2",
      country: "",
      place_name: "Atlantic",
      kind: "sea",
      date: "2026-09-27",
    })
    assert.equal(keyOf(crossing), "days:/atlantic-crossing")
    assert.equal(keyOf(atlantic), "days:/atlantic")
    assert.notEqual(keyOf(crossing), keyOf(atlantic))
    assert.notEqual(keyOf(crossing), keyOf(halifax()))
    assert.equal(lib.shouldRequest(crossing, spec, []), true)
    assert.equal(lib.shouldRequest(atlantic, spec, []), true)
    const secondCrossing = halifax({
      id: "day6",
      country: "",
      place_name: "Atlantic crossing",
      kind: "sea",
      date: "2026-10-01",
    })
    assert.equal(keyOf(secondCrossing), keyOf(crossing))
    const after = [liveRow({ subject_key: keyOf(crossing), status: "requested" })]
    assert.equal(lib.shouldRequest(secondCrossing, spec, after), false)
    const body = lib.thinCreateBody(crossing)
    assert.equal(body.subject_collection, "days")
    assert.equal(body.subject_id, "day5")
    assert.equal("subject_key" in body, false)
  })

  it("two days with the same country and place_name share one key (edge)", () => {
    const first = halifax({ id: "day4" })
    const second = halifax({ id: "day5", kind: "sea", date: "2026-09-30" })
    assert.equal(keyOf(first), keyOf(second))
    assert.equal(keyOf(first), "days:canada/halifax")
    assert.equal(lib.shouldRequest(first, spec, []), true)
    const afterFirst = [liveRow({ subject_key: keyOf(first), status: "requested" })]
    assert.equal(lib.shouldRequest(second, spec, afterFirst), false)
  })

  it("place_name or country change on update requests a new key (edge)", () => {
    const prev = halifax()
    const next = halifax({ country: "Portugal", place_name: "Ponta Delgada" })
    assert.notEqual(keyOf(prev), keyOf(next))
    const live = [liveRow({ subject_key: keyOf(prev), status: "published" })]
    assert.equal(lib.shouldRequest(next, spec, live, prev), true)
    assert.equal(
      lib.shouldRequest(halifax({ notes: "edited" }), spec, [], prev),
      false
    )
    const countryOnly = halifax({ country: "Portugal" })
    assert.equal(lib.shouldRequest(countryOnly, spec, [], prev), true)
  })

  it("missing or unknown spec does not request and does not throw (error)", () => {
    const day = halifax()
    assert.doesNotThrow(() => lib.shouldRequest(day, undefined, []))
    assert.doesNotThrow(() => lib.shouldRequest(day, null, []))
    assert.equal(lib.shouldRequest(day, undefined, []), false)
    assert.equal(lib.shouldRequest(day, null, []), false)
    assert.equal(lib.shouldRequest(day, {}, []), false)
    assert.equal(lib.shouldRequest(day, { roles: ["banner"] }, []), false)
  })

  it("empty days list or missing day id does not request and does not throw (boundary)", () => {
    assert.doesNotThrow(() => lib.shouldRequest(undefined, spec, []))
    assert.doesNotThrow(() => lib.shouldRequest(null, spec, []))
    assert.doesNotThrow(() => lib.liveDuplicateExists(undefined, "days:canada/halifax", "postcard"))
    assert.doesNotThrow(() => lib.thinCreateBody(undefined))
    assert.equal(lib.shouldRequest(undefined, spec, []), false)
    assert.equal(lib.shouldRequest(null, spec, []), false)
    assert.equal(
      lib.shouldRequest(
        { country: "Canada", place_name: "Halifax" },
        spec,
        []
      ),
      false
    )
    assert.equal(lib.shouldRequest({ id: "" }, spec, []), false)
    const created = []
    const days = []
    for (let i = 0; i < days.length; i++) {
      if (lib.shouldRequest(days[i], spec, [])) {
        created.push(lib.thinCreateBody(days[i]))
      }
    }
    assert.deepEqual(created, [])
    assert.equal(lib.liveDuplicateExists(undefined, "days:canada/halifax", "postcard"), false)
    assert.equal(lib.liveDuplicateExists([], "days:canada/halifax", "postcard"), false)
  })
})

/**
 * The structural half of invariant I3.
 *
 * The prose rule - "a new subject type is a catalog row, never a new file" -
 * is what the artwork/caption twinning already broke once, because nothing
 * enforced it. These three guards enforce it. They are deliberately about the
 * SHAPE of the tree rather than about behaviour: a correct second copy would
 * pass every behavioural test in this file and still be the defect.
 */
describe("no per-subject enqueue library can come back (I3)", () => {
  function hookFiles() {
    return readdirSync(hooksDir).filter((n) => n.endsWith(".js"))
  }

  function bodyOf(name) {
    return readFileSync(join(hooksDir, name), "utf8")
  }

  it("no per-subject enqueue library exists, on either side (expected)", () => {
    const perSubject = hookFiles().filter((n) =>
      /_(artwork|caption)_lib\.js$/.test(n)
    )
    assert.deepEqual(
      perSubject,
      [],
      "a per-subject enqueue library is back: " + perSubject.join(", ")
    )
    const perSubjectHooks = hookFiles().filter((n) =>
      /^(days|occasions)_(artwork|caption)\.pb\.js$/.test(n)
    )
    assert.deepEqual(perSubjectHooks, [])
  })

  it("exactly one .pb.js registers after-success derivation (expected)", () => {
    // Two wired halves would enqueue every asset twice, silently. Other hooks
    // may listen on after-create for their own reasons; what must be unique is
    // the one that drives the derivation engine.
    const wired = hookFiles().filter(
      (n) =>
        n.endsWith(".pb.js") &&
        /pipeline\/enqueue\.js/.test(bodyOf(n)) &&
        /onRecordAfterCreateSuccess/.test(bodyOf(n))
    )
    assert.deepEqual(wired, ["derive.pb.js"])
    const hook = bodyOf("derive.pb.js")
    assert.match(hook, /onRecordAfterCreateSuccess/)
    assert.match(hook, /onRecordAfterUpdateSuccess/)
    assert.match(hook, /pipeline\/enqueue\.js/)
    assert.doesNotMatch(hook, /AFTER_WRITE/)
    assert.doesNotMatch(hook, /onRecordCreateRequest/)
    assert.doesNotMatch(hook, /onRecordUpdateRequest/)
    assert.doesNotMatch(hook, /artwork-worker/)
    assert.doesNotMatch(hook, /status:\s*["']approved["']/)
    // The one wired half must not know which subject it is looking at.
    assert.doesNotMatch(hook, /"days"|'days'|"occasions"|'occasions'/)
  })

  it("no hook or tool requires a per-subject enqueue library (error)", () => {
    const offenders = []
    for (const name of hookFiles()) {
      if (/require\([^)]*_(artwork|caption)_lib\.js/.test(bodyOf(name))) {
        offenders.push("pb_hooks/" + name)
      }
    }
    for (const name of readdirSync(join(root, "host/tools")).filter((n) => n.endsWith(".mjs"))) {
      const body = readFileSync(join(root, "host/tools", name), "utf8")
      if (/require\([^)]*_(artwork|caption)_lib\.js/.test(body)) {
        offenders.push("host/tools/" + name)
      }
    }
    assert.deepEqual(offenders, [], "still reaching for a retired twin: " + offenders.join(", "))
  })

  it("artwork.pb.js does not branch on the subject collection (expected)", () => {
    // The four occasions-only pieces are ARTWORK_OF data now. A branch here is
    // exactly what the engine replaced.
    const hook = bodyOf("artwork.pb.js")
    assert.doesNotMatch(hook, /collection === "occasions"/)
    assert.doesNotMatch(hook, /contextFromOccasion/)
    assert.doesNotMatch(hook, /enrichOccasionFromDay/)
  })
})
