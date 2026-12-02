/**
 * Coalescing policy, per descriptor.
 *
 * The two policies are opposites and must stay that way: artwork treats an
 * approved row as a cache hit (Brief 08), captions must not, because a
 * finished sentence has to refresh beside its last-good text (Brief 09 K25).
 * An engine that defaulted either way would silently break the other.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const coalesce = require(join(hooksDir, "pipeline/coalesce.js"))
const { ARTWORK_DESCRIPTOR, CAPTION_DESCRIPTOR } = require(
  join(hooksDir, "pipeline/descriptors.js")
)

const KEY = "days:canada/halifax"

function row(over) {
  return { id: "a1", subject_key: KEY, role: "postcard", status: "published", ...(over || {}) }
}

function artworkCtx() {
  return {
    subjectKey: KEY,
    role: ARTWORK_DESCRIPTOR.role,
    liveStatuses: ARTWORK_DESCRIPTOR.liveStatuses,
  }
}

function captionCtx(factsHash) {
  return {
    subjectKey: KEY,
    role: CAPTION_DESCRIPTOR.role,
    liveStatuses: CAPTION_DESCRIPTOR.liveStatuses,
    lastGoodStatuses: ["approved", "published"],
    factsHash: factsHash,
  }
}

describe("liveDuplicateExists", () => {
  it("every live status is a hit and every terminal one is not (expected)", () => {
    for (const status of ARTWORK_DESCRIPTOR.liveStatuses) {
      assert.equal(
        coalesce.liveDuplicateExists([row({ status })], KEY, "postcard", ARTWORK_DESCRIPTOR.liveStatuses),
        true,
        status
      )
    }
    for (const status of ["failed", "rejected", "superseded"]) {
      assert.equal(
        coalesce.liveDuplicateExists([row({ status })], KEY, "postcard", ARTWORK_DESCRIPTOR.liveStatuses),
        false,
        status
      )
    }
  })

  it("another key, another role, a null row, and no key all miss (boundary)", () => {
    const statuses = ARTWORK_DESCRIPTOR.liveStatuses
    assert.equal(coalesce.liveDuplicateExists([row({ subject_key: "days:x" })], KEY, "postcard", statuses), false)
    assert.equal(coalesce.liveDuplicateExists([row({ role: "hero" })], KEY, "postcard", statuses), false)
    assert.equal(coalesce.liveDuplicateExists([null, row()], KEY, "postcard", statuses), true)
    assert.equal(coalesce.liveDuplicateExists([row()], "", "postcard", statuses), false)
    assert.equal(coalesce.liveDuplicateExists(undefined, KEY, "postcard", statuses), false)
    assert.equal(coalesce.liveDuplicateExists([row()], KEY, "postcard", undefined), false)
  })
})

describe("skip-if-live is artwork's policy", () => {
  it("no live row creates, an approved row skips (expected)", () => {
    assert.deepEqual(coalesce.decide([], "skip-if-live", artworkCtx()), { action: "create" })
    assert.deepEqual(
      coalesce.decide([row({ status: "approved" })], "skip-if-live", artworkCtx()),
      { action: "noop" }
    )
    assert.deepEqual(
      coalesce.decide([row({ status: "published" })], "skip-if-live", artworkCtx()),
      { action: "noop" }
    )
  })

  it("never restamps and never supersedes (edge)", () => {
    const out = coalesce.decide([row({ status: "requested" })], "skip-if-live", artworkCtx())
    assert.equal(out.action, "noop")
    assert.equal("supersedes" in out, false)
    assert.equal(ARTWORK_DESCRIPTOR.coalescePolicy, "skip-if-live")
    assert.ok(ARTWORK_DESCRIPTOR.liveStatuses.includes("approved"))
  })
})

describe("restamp-and-supersede is the caption policy (K25)", () => {
  it("a pending row restamps on a moved hash and no-ops on the same hash (expected)", () => {
    const pending = row({ id: "c1", role: "hero", status: "requested", facts_hash: "h1" })
    assert.deepEqual(coalesce.decide([pending], "restamp-and-supersede", captionCtx("h1")), {
      action: "noop",
      id: "c1",
    })
    assert.deepEqual(coalesce.decide([pending], "restamp-and-supersede", captionCtx("h2")), {
      action: "restamp",
      id: "c1",
    })
  })

  it("last-good approved supersedes rather than blocking (expected)", () => {
    const approved = row({ id: "c9", role: "hero", status: "approved", facts_hash: "h1" })
    assert.deepEqual(coalesce.decide([approved], "restamp-and-supersede", captionCtx("h1")), {
      action: "noop",
      id: "c9",
    })
    assert.deepEqual(coalesce.decide([approved], "restamp-and-supersede", captionCtx("h2")), {
      action: "create",
      supersedes: "c9",
    })
    assert.equal(CAPTION_DESCRIPTOR.liveStatuses.includes("approved"), false)
  })

  it("no rows at all still creates (boundary)", () => {
    assert.deepEqual(coalesce.decide([], "restamp-and-supersede", captionCtx("h1")), {
      action: "create",
    })
    assert.deepEqual(coalesce.decide(null, "restamp-and-supersede", captionCtx("h1")), {
      action: "create",
    })
  })

  it("an unknown policy raises rather than guessing (error)", () => {
    assert.throws(() => coalesce.decide([], "whatever", artworkCtx()), /unknown coalescePolicy/)
    assert.throws(() => coalesce.decide([], undefined, undefined), /unknown coalescePolicy/)
  })

  it("requestAsset names a skip-if-live hit LIVE_DUPLICATE (expected)", () => {
    const live = row({ id: "art1", status: "published" })
    const hit = coalesce.requestAsset(ARTWORK_DESCRIPTOR, {
      rows: [live],
      subjectKey: KEY,
      role: "postcard",
    })
    assert.equal(hit.ok, false)
    assert.equal(hit.code, "LIVE_DUPLICATE")
    assert.equal(hit.id, "art1")
    assert.equal(hit.subject_key, KEY)
    const open = coalesce.requestAsset(ARTWORK_DESCRIPTOR, {
      rows: [],
      subjectKey: KEY,
      role: "postcard",
    })
    assert.equal(open.ok, true)
    assert.equal(open.code, "create")
    const sameFacts = coalesce.requestAsset(CAPTION_DESCRIPTOR, {
      rows: [row({ status: "approved", facts_hash: "h1", role: "hero" })],
      subjectKey: KEY,
      role: "hero",
      factsHash: "h1",
    })
    assert.equal(sameFacts.ok, true)
    assert.equal(sameFacts.code, "noop")
    assert.notEqual(sameFacts.code, "LIVE_DUPLICATE")
  })
})
