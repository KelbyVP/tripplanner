/**
 * Seam: AFTER_WRITE.walks -> after_write_lib.assertWalkSubjectScope.
 *
 * A walk row is a derived artifact that carries a scope, so it must never sit
 * in a different scope from the day it describes (invariant I6). The check is
 * NAMED in catalog.AFTER_WRITE and its body lives here, never in scope_lib.js
 * (gap S3), and the kernel runs it on the model hooks so an app.save() from the
 * engine is checked exactly as an HTTP write is (C1/C24).
 *
 * The body is the SHARED subject-scope body, not a third hand copy of the
 * artwork one: the artwork, caption and walk checks are the same six failures
 * with a different table name and a different noun in the message.
 */
import { describe, it, beforeEach } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

class BadRequestError extends Error {
  constructor(message) {
    super(message)
    this.name = "BadRequestError"
  }
}

function recordOf(fields) {
  return {
    get(name) {
      return fields[name]
    },
  }
}

function walkRow(over) {
  return recordOf({
    subject_collection: "days",
    subject_id: "day4",
    role: "ashore",
    scope: "scopeA",
    ...(over || {}),
  })
}

function appWithSubject(scope) {
  return {
    findRecordById() {
      return recordOf({ scope: scope })
    },
  }
}

describe("assertWalkSubjectScope", () => {
  let lib

  beforeEach(() => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    lib = require(join(hooksDir, "shared/after_write_lib.js"))
  })

  it("accepts a days walk row on the subject's own scope (expected)", () => {
    assert.doesNotThrow(() => lib.assertWalkSubjectScope(appWithSubject("scopeA"), walkRow()))
  })

  it("refuses a subject day in another scope (error)", () => {
    assert.throws(
      () => lib.assertWalkSubjectScope(appWithSubject("scopeB"), walkRow()),
      /walk scope must match subject scope/
    )
  })

  it("refuses a collection outside WALK_OF and a role outside its list (error)", () => {
    assert.throws(
      () =>
        lib.assertWalkSubjectScope(
          appWithSubject("scopeA"),
          walkRow({ subject_collection: "occasions" })
        ),
      /subject_collection is not a key of WALK_OF/
    )
    assert.throws(
      () => lib.assertWalkSubjectScope(appWithSubject("scopeA"), walkRow({ subject_collection: null })),
      /subject_collection is not a key of WALK_OF/
    )
    assert.throws(
      () => lib.assertWalkSubjectScope(appWithSubject("scopeA"), walkRow({ role: "postcard" })),
      /role is not in WALK_OF\[days\].roles/
    )
    assert.throws(
      () => lib.assertWalkSubjectScope(appWithSubject("scopeA"), walkRow({ role: null })),
      /role is not in WALK_OF\[days\].roles/
    )
  })

  it("refuses a missing subject_id and a subject that is not there (error)", () => {
    assert.throws(
      () => lib.assertWalkSubjectScope(appWithSubject("scopeA"), walkRow({ subject_id: "" })),
      /subject_id is required/
    )
    assert.throws(
      () =>
        lib.assertWalkSubjectScope(
          {
            findRecordById() {
              throw new Error("gone")
            },
          },
          walkRow()
        ),
      /subject_id not found/
    )
  })

  it("refuses a blank scope on either side (boundary)", () => {
    assert.throws(
      () => lib.assertWalkSubjectScope(appWithSubject(""), walkRow()),
      /walk and subject must both have a non-empty scope/
    )
    assert.throws(
      () => lib.assertWalkSubjectScope(appWithSubject("scopeA"), walkRow({ scope: "" })),
      /walk and subject must both have a non-empty scope/
    )
    // A relation reads back as { id }, and that is still a scope.
    assert.doesNotThrow(() =>
      lib.assertWalkSubjectScope(appWithSubject({ id: "scopeA" }), walkRow({ scope: { id: "scopeA" } }))
    )
  })

  it("is the shared body, not a third hand copy (expected, I3)", () => {
    const source = readFileSync(join(hooksDir, "shared/after_write_lib.js"), "utf8")
    const bodies = [...source.matchAll(/function assert(Artwork|Caption|Walk)SubjectScope\(/g)]
    assert.equal(bodies.length, 3, "the three subject-scope checks are not all declared")
    // Each is a one-line call into the shared body. A hand-written third copy
    // would carry its own findRecordById, and that is what this refuses.
    const copies = [
      ...source.matchAll(/function assert(?:Artwork|Caption|Walk)SubjectScope\([^)]*\)\s*\{([^}]*)\}/g),
    ]
    assert.equal(copies.length, 3)
    for (const copy of copies) {
      assert.match(copy[1], /assertSubjectScopeMatch\(/)
      assert.doesNotMatch(copy[1], /findRecordById/)
    }
  })

  it("every AFTER_WRITE name resolves in BOTH the lib and the dispatch table (expected)", () => {
    // Two lists have to agree: catalog.AFTER_WRITE names a check, and
    // dispatch/after_write.js's AFTER_WRITE_IMPL binds that name to a body. A
    // name present in one and absent from the other is not a test failure - it
    // is PocketBase refusing to boot, which on :8091 is a bricked server. This
    // is the assertion that turns that into a red gate instead.
    const catalog = require(join(hooksDir, "catalog.js"))
    const dispatch = require(join(hooksDir, "dispatch/after_write.js"))
    assert.equal(catalog.AFTER_WRITE.walks, "assertWalkSubjectScope")
    // A collection may name a LIST since TDD step 2.9 (`artworks` registers the
    // scope match and the likeness consent).
    const registered = []
    for (const entry of Object.values(catalog.AFTER_WRITE)) {
      for (const name of dispatch.checkNamesFor(entry)) registered.push(name)
    }
    for (const name of registered) {
      assert.equal(typeof lib[name], "function", name + " has no body in after_write_lib")
      assert.equal(
        typeof dispatch.AFTER_WRITE_IMPL[name],
        "function",
        name + " is not registered in dispatch/after_write.js"
      )
      assert.doesNotThrow(() => dispatch.resolveAfterWriteCheck(name), name)
    }
    for (const name of Object.keys(dispatch.AFTER_WRITE_IMPL)) {
      assert.ok(
        registered.includes(name),
        name + " is registered but no collection names it"
      )
    }
  })
})
