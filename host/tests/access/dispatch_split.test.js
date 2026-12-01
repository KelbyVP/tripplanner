/**
 * Gap S3: scope_lib.js mixes the access kernel with the dispatch engine.
 *
 * TDD 01 section 6.1 gives Plane 1 (access) membership, visibility, stamping,
 * immutability and delete admission. Section 6.2 gives Plane 2 (dispatch) the
 * job of routing a write to its checks from a table, and says that engine -
 * "now buried in scope_lib.js" - moves to host/pb_hooks/dispatch/.
 *
 * Brief 12 K17 depends on the move having happened: assertDayAshore "registers
 * in the dispatch module, not in scope_lib.js", and names scope_lib.js as the
 * churn hotspot that a new entry would collide in.
 *
 * Today host/pb_hooks/dispatch/ does not exist and scope_lib.js is 435 lines
 * holding both halves. These tests fail until the split lands.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readdirSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")
const dispatchDir = join(hooksDir, "dispatch")

/** The four names that make up the AFTER_WRITE dispatch engine. */
const ENGINE = [
  "runAfterWriteChecks",
  "resolveAfterWriteCheck",
  "validateAfterWriteCatalog",
  "AFTER_WRITE_IMPL",
]

class ApiError extends Error {
  constructor(name, msg) {
    super(msg)
    this.name = name
    this.value = msg
  }
}

function installGlobals() {
  globalThis.__hooks = hooksDir
  globalThis.BadRequestError = class BadRequestError extends ApiError {
    constructor(msg) {
      super("BadRequestError", msg)
    }
  }
  globalThis.ForbiddenError = class ForbiddenError extends ApiError {
    constructor(msg) {
      super("ForbiddenError", msg)
    }
  }
  globalThis.NotFoundError = class NotFoundError extends ApiError {
    constructor(msg) {
      super("NotFoundError", msg)
    }
  }
}

/**
 * The module under host/pb_hooks/dispatch/ that exports the engine, whatever it
 * is called. The filename is the implementer's call; the home directory is not.
 */
function loadDispatchEngine() {
  installGlobals()
  assert.ok(
    existsSync(dispatchDir),
    "host/pb_hooks/dispatch/ does not exist; the AFTER_WRITE engine is still buried in scope_lib.js (S3)"
  )
  const files = readdirSync(dispatchDir).filter((f) => f.endsWith(".js"))
  assert.ok(files.length > 0, "host/pb_hooks/dispatch/ holds no module")
  for (const f of files) {
    let mod
    try {
      mod = require(join(dispatchDir, f))
    } catch (err) {
      continue
    }
    if (mod && ENGINE.every((n) => mod[n] !== undefined)) return mod
  }
  assert.fail(
    "no module under host/pb_hooks/dispatch/ exports the AFTER_WRITE engine (" +
      ENGINE.join(", ") +
      "); found: " +
      files.join(", ")
  )
}

describe("the dispatch engine lives under host/pb_hooks/dispatch/ (S3)", () => {
  it("host/pb_hooks/dispatch/ exists (expected)", () => {
    assert.ok(
      existsSync(dispatchDir),
      "TDD 01 section 6.2 moves the dispatch engine here; Brief 12 K17 registers into it"
    )
  })

  it("the dispatch module exports the whole AFTER_WRITE engine (expected)", () => {
    const mod = loadDispatchEngine()
    for (const name of ENGINE) {
      assert.notEqual(mod[name], undefined, "dispatch must export " + name)
    }
    assert.equal(typeof mod.runAfterWriteChecks, "function")
    assert.equal(typeof mod.resolveAfterWriteCheck, "function")
    assert.equal(typeof mod.validateAfterWriteCatalog, "function")
  })

  it("every catalog AFTER_WRITE name resolves through dispatch (expected)", () => {
    const mod = loadDispatchEngine()
    const catalog = require(join(hooksDir, "catalog.js"))
    const map = catalog.AFTER_WRITE || {}
    const names = Object.keys(map)
    assert.ok(names.length > 0, "catalog.AFTER_WRITE is empty")
    for (const collection of names) {
      // A collection may name more than one check since TDD step 2.9
      // (`artworks` needs the scope match AND likeness consent), so the entry
      // is read through checkNamesFor rather than as a bare string.
      const checks = mod.checkNamesFor(map[collection])
      assert.ok(checks.length > 0, collection + " names no check")
      for (const name of checks) {
        assert.equal(
          typeof mod.resolveAfterWriteCheck(name),
          "function",
          collection + " -> " + name
        )
      }
    }
  })

  it("an unknown check name fails loudly through dispatch (error)", () => {
    const mod = loadDispatchEngine()
    assert.throws(
      () => mod.resolveAfterWriteCheck("assertNoSuchThing"),
      /unknown check/,
      "a typo in catalog.js must not silently disable an integrity guard (I5)"
    )
  })

  it("runAfterWriteChecks no-ops an unknown collection and runs a named check (expected)", () => {
    const mod = loadDispatchEngine()
    const app = {
      findCollectionByNameOrId() {
        throw new Error("schema not ready")
      },
    }
    mod.runAfterWriteChecks(app, "trips", { get: () => "" })
    assert.throws(
      () => mod.runAfterWriteChecks(app, "outfits", { get: () => "" }),
      /outfit.occasion is required/
    )
  })

  it("validateAfterWriteCatalog rejects an unknown check name (error)", () => {
    const mod = loadDispatchEngine()
    mod.validateAfterWriteCatalog(null)
    const app = {
      findCollectionByNameOrId() {
        throw new Error("schema not ready")
      },
    }
    mod.validateAfterWriteCatalog(app)
    const catalog = require(join(hooksDir, "catalog.js"))
    const orig = catalog.AFTER_WRITE.album_media
    catalog.AFTER_WRITE.album_media = "noSuchFn"
    try {
      assert.throws(() => mod.validateAfterWriteCatalog(null), /unknown check/)
    } finally {
      catalog.AFTER_WRITE.album_media = orig
    }
  })

  it("scope_lib.js no longer carries the dispatch engine (boundary)", () => {
    installGlobals()
    const scopeLib = require(join(hooksDir, "shared/scope_lib.js"))
    for (const name of ENGINE) {
      assert.equal(
        scopeLib[name],
        undefined,
        "scope_lib.js still exports " +
          name +
          "; Brief 12 K17 requires an AFTER_WRITE check to register in dispatch/, never in scope_lib.js"
      )
    }
  })

  it("scope_lib.js keeps the access half (boundary)", () => {
    installGlobals()
    const scopeLib = require(join(hooksDir, "shared/scope_lib.js"))
    for (const name of [
      "assertMembershipInvariant",
      "recomputeVisiblePeers",
      "userInMembers",
      "previousMembers",
    ]) {
      assert.equal(
        typeof scopeLib[name],
        "function",
        "membership stays in Plane 1 (TDD 01 section 6.1); " + name + " must not move"
      )
    }
  })
})
