/**
 * Seed artwork-client editor (Brief 06b Stage 3.4).
 * planSeed is pure. Tests do not start PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"
import {
  DEFAULT_ARTWORK_EMAIL,
  planSeed,
} from "../../tools/seed-artwork-client-lib.mjs"

const root = repoRoot()
const EMAIL = "artwork-client@tripplanner.local"

function scopeA(over) {
  return {
    id: "scopeA",
    members: ["kelby", "jill"],
    editors: ["kelby"],
    ...(over || {}),
  }
}

describe("DEFAULT_ARTWORK_EMAIL", () => {
  it("is the locked artwork-client identity (expected)", () => {
    assert.equal(DEFAULT_ARTWORK_EMAIL, "artwork-client@tripplanner.local")
    assert.equal(DEFAULT_ARTWORK_EMAIL, EMAIL)
  })
})

describe("planSeed", () => {
  it("creates the user and adds editor plus member when missing (expected)", () => {
    const plan = planSeed([], [scopeA()], EMAIL)
    assert.equal(plan.ok, true)
    assert.equal(plan.createUser, true)
    assert.equal(plan.userId, "")
    assert.equal(plan.email, EMAIL)
    assert.equal(plan.scopeUpdates.length, 1)
    assert.deepEqual(plan.scopeUpdates[0], {
      id: "scopeA",
      addMember: true,
      addEditor: true,
    })
  })

  it("does not duplicate when the user is already an editor (expected)", () => {
    const plan = planSeed(
      [{ id: "ac1", email: EMAIL }],
      [scopeA({ members: ["kelby", "ac1"], editors: ["kelby", "ac1"] })],
      EMAIL
    )
    assert.equal(plan.ok, true)
    assert.equal(plan.createUser, false)
    assert.equal(plan.userId, "ac1")
    assert.equal(plan.scopeUpdates[0].addMember, false)
    assert.equal(plan.scopeUpdates[0].addEditor, false)
  })

  it("adds editor only when the user is already a member (edge)", () => {
    const plan = planSeed(
      [{ id: "ac1", email: EMAIL }],
      [scopeA({ members: ["kelby", "ac1"], editors: ["kelby"] })],
      EMAIL
    )
    assert.equal(plan.ok, true)
    assert.equal(plan.createUser, false)
    assert.equal(plan.userId, "ac1")
    assert.equal(plan.scopeUpdates[0].addMember, false)
    assert.equal(plan.scopeUpdates[0].addEditor, true)
  })

  it("adds member and editor when the user exists off the scope (edge)", () => {
    const plan = planSeed(
      [{ id: "ac1", email: EMAIL }],
      [scopeA()],
      EMAIL
    )
    assert.equal(plan.ok, true)
    assert.equal(plan.createUser, false)
    assert.equal(plan.userId, "ac1")
    assert.equal(plan.scopeUpdates[0].addMember, true)
    assert.equal(plan.scopeUpdates[0].addEditor, true)
  })

  it("adds member only when the user is already an editor (edge)", () => {
    const plan = planSeed(
      [{ id: "ac1", email: EMAIL }],
      [scopeA({ members: ["kelby"], editors: ["kelby", "ac1"] })],
      EMAIL
    )
    assert.equal(plan.ok, true)
    assert.equal(plan.scopeUpdates[0].addMember, true)
    assert.equal(plan.scopeUpdates[0].addEditor, false)
  })

  it("matches email case-insensitively and keeps the requested address (edge)", () => {
    const plan = planSeed(
      [{ id: "ac1", email: "Artwork-Client@TripPlanner.Local" }],
      [scopeA({ members: [{ id: "ac1" }], editors: [{ id: "ac1" }] })],
      "  ARTWORK-CLIENT@tripplanner.local  "
    )
    assert.equal(plan.ok, true)
    assert.equal(plan.createUser, false)
    assert.equal(plan.userId, "ac1")
    assert.equal(plan.email, "ARTWORK-CLIENT@tripplanner.local")
    assert.equal(plan.scopeUpdates[0].addMember, false)
    assert.equal(plan.scopeUpdates[0].addEditor, false)
  })

  it("plans each scope on its own lists (edge)", () => {
    const plan = planSeed(
      [{ id: "ac1", email: EMAIL }],
      [
        scopeA({ members: ["ac1"], editors: ["ac1"] }),
        { id: "scopeB", members: ["kelby"], editors: ["kelby"] },
      ],
      EMAIL
    )
    assert.equal(plan.ok, true)
    assert.equal(plan.createUser, false)
    assert.deepEqual(plan.scopeUpdates, [
      { id: "scopeA", addMember: false, addEditor: false },
      { id: "scopeB", addMember: true, addEditor: true },
    ])
  })

  it("refuses a missing email (error)", () => {
    const missing = planSeed([], [scopeA()], undefined)
    assert.equal(missing.ok, false)
    assert.match(String(missing.error), /email/)
    assert.equal(missing.createUser, false)
    assert.equal(Array.isArray(missing.scopeUpdates), true)
    assert.equal(missing.scopeUpdates.length, 0)

    const empty = planSeed([], [scopeA()], "")
    assert.equal(empty.ok, false)
    assert.match(String(empty.error), /email/)

    const blank = planSeed([], [scopeA()], "   ")
    assert.equal(blank.ok, false)
    assert.match(String(blank.error), /email/)
  })

  it("refuses an empty scope list (boundary)", () => {
    const none = planSeed([], [], EMAIL)
    assert.equal(none.ok, false)
    assert.match(String(none.error), /scope/)
    assert.equal(none.createUser, false)

    const undef = planSeed(undefined, undefined, EMAIL)
    assert.equal(undef.ok, false)
    assert.match(String(undef.error), /scope/)

    const noId = planSeed([], [{ members: [], editors: [] }], EMAIL)
    assert.equal(noId.ok, false)
    assert.match(String(noId.error), /scope/)
  })

  it("treats a missing users list as no user (boundary)", () => {
    const plan = planSeed(null, [scopeA({ members: null, editors: null })], EMAIL)
    assert.equal(plan.ok, true)
    assert.equal(plan.createUser, true)
    assert.equal(plan.userId, "")
    assert.deepEqual(plan.scopeUpdates[0], {
      id: "scopeA",
      addMember: true,
      addEditor: true,
    })
  })
})

describe("seed-artwork-client CLI", () => {
  it("seeds admin env, sets the artwork password, and does not run the worker (source)", () => {
    const cliSrc = readFileSync(
      join(root, "host/tools/seed-artwork-client.mjs"),
      "utf8"
    )
    const libSrc = readFileSync(
      join(root, "host/tools/seed-artwork-client-lib.mjs"),
      "utf8"
    )
    assert.match(cliSrc, /planSeed/)
    assert.match(cliSrc, /TP_ADMIN_EMAIL/)
    assert.match(cliSrc, /TP_ADMIN_PASSWORD/)
    assert.match(cliSrc, /TP_URL/)
    assert.match(cliSrc, /TP_ARTWORK_PASSWORD/)
    assert.match(cliSrc, /artwork-client@tripplanner\.local/)
    assert.match(cliSrc, /findEscapeTrip/)
    assert.match(cliSrc, /members/)
    assert.match(cliSrc, /editors/)
    assert.doesNotMatch(cliSrc, /artwork-worker/)
    assert.doesNotMatch(libSrc, /artwork-worker/)
    assert.doesNotMatch(cliSrc, /approveArtwork|status:\s*["']approved["']/)
    assert.doesNotMatch(libSrc, /approveArtwork|status:\s*["']approved["']/)
    assert.doesNotMatch(cliSrc, /connectWorker/)
  })
})
