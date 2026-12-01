/**
 * Seam 2 — CAPTION_OF catalog (Brief 09).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { hasPb, authAdmin } from "../support/index.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const catalog = require(join(root, "host/pb_hooks/catalog.js"))
const { RULES } = require(join(root, "host/pb_hooks/collection_rules.js"))

function fieldNames(col) {
  return (col.fields || []).map((f) => f.name)
}

describe("CAPTION_OF vs ARTWORK_OF", () => {
  it("caption subjectKey is date; artwork stays country+place_name (expected)", () => {
    assert.deepEqual(catalog.CAPTION_OF.days.subjectKey, ["date"])
    assert.deepEqual(catalog.ARTWORK_OF.days.subjectKey, ["country", "place_name"])
    assert.deepEqual(catalog.CAPTION_OF.days.roles, ["hero"])
    assert.equal(catalog.ARTWORK_OF.days.roles.includes("hero"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "captions"), false)
  })

  it("AFTER_WRITE names assertCaptionSubjectScope and every name is an IMPL key (expected)", () => {
    assert.equal(catalog.AFTER_WRITE.captions, "assertCaptionSubjectScope")
    // Gap S3: the registry moved out of scope_lib.js into the dispatch module.
    const dispatch = require(join(root, "host/pb_hooks/dispatch/after_write.js"))
    const implKeys = Object.keys(dispatch.AFTER_WRITE_IMPL)
    // A collection may name a LIST since TDD step 2.9 (`artworks` registers
    // the scope match and the likeness consent).
    const named = new Set()
    for (const [collection, entry] of Object.entries(catalog.AFTER_WRITE)) {
      for (const fnName of dispatch.checkNamesFor(entry)) {
        assert.ok(implKeys.includes(fnName), collection + " -> " + fnName)
        assert.equal(typeof dispatch.AFTER_WRITE_IMPL[fnName], "function")
        named.add(fnName)
      }
    }
    for (const fnName of implKeys) {
      assert.ok(named.has(fnName), fnName + " has no catalog AFTER_WRITE line")
    }
  })
})

describe("CAPTION_OF live schema", { skip: !hasPb }, () => {
  let schema
  let captions
  let days

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    schema = {}
    for (const c of cols) {
      schema[c.name] = fieldNames(c)
    }
    captions = await pb.collections.getOne("captions")
    days = await pb.collections.getOne("days")
  })

  it("every CAPTION_OF key names a real collection (expected)", () => {
    for (const name of Object.keys(catalog.CAPTION_OF)) {
      assert.ok(schema[name], "missing collection " + name)
    }
  })

  it("every facts entry names a real field (expected)", () => {
    for (const [name, spec] of Object.entries(catalog.CAPTION_OF)) {
      for (const fact of spec.facts) {
        assert.ok(schema[name].includes(fact), name + " missing field " + fact)
      }
    }
  })

  it("captions are T8 and days are T8R (expected)", () => {
    assert.equal(captions.listRule, RULES.T8.listRule)
    assert.equal(captions.viewRule, RULES.T8.viewRule)
    assert.equal(captions.updateRule, RULES.T8.updateRule)
    assert.equal(captions.createRule, RULES.T1.createRule)
    assert.equal(captions.deleteRule, RULES.T1.deleteRule)
    assert.equal(days.listRule, RULES.T8R.listRule)
    assert.equal(days.createRule, RULES.T1.createRule)
  })

  it("pending-only unique index excludes approved and published (expected)", () => {
    const idx = (captions.indexes || []).join("\n")
    assert.match(idx, /idx_captions_pending/)
    assert.match(idx, /status != 'approved'/)
    assert.match(idx, /status != 'published'/)
  })
})

describe("assertCaptionSubjectScope", () => {
  const hooksDir = join(root, "host/pb_hooks")
  class BadRequestError extends Error {
    constructor(msg) {
      super(msg)
      this.value = msg
      this.name = "BadRequestError"
    }
  }

  function recordOf(fields) {
    return { get: (name) => fields[name] }
  }

  function appWithSubject(scope) {
    return {
      findRecordById() {
        return { get: (name) => (name === "scope" ? scope : "") }
      },
    }
  }

  function callAssert(fields, subjectScope) {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const checks = require(join(hooksDir, "shared/after_write_lib.js"))
    checks.assertCaptionSubjectScope(
      appWithSubject(subjectScope == null ? fields.scope : subjectScope),
      recordOf(fields)
    )
  }

  it("accepts hero on days (expected)", () => {
    assert.doesNotThrow(() =>
      callAssert({
        subject_collection: "days",
        subject_id: "day3",
        role: "hero",
        scope: "scopeA",
      })
    )
  })

  it("rejects unknown collection (error)", () => {
    assert.throws(
      () =>
        callAssert({
          subject_collection: "places",
          subject_id: "p1",
          role: "hero",
          scope: "scopeA",
        }),
      (err) => /CAPTION_OF/.test(String(err && err.message))
    )
  })

  it("rejects unknown role (error)", () => {
    assert.throws(
      () =>
        callAssert({
          subject_collection: "days",
          subject_id: "day3",
          role: "postcard",
          scope: "scopeA",
        }),
      (err) => /role/.test(String(err && err.message))
    )
  })

  it("rejects scope mismatch (error)", () => {
    assert.throws(
      () =>
        callAssert(
          {
            subject_collection: "days",
            subject_id: "day3",
            role: "hero",
            scope: "scopeA",
          },
          "scopeB"
        ),
      (err) => /scope/.test(String(err && err.message))
    )
  })

  it("rejects empty subject_id (error)", () => {
    assert.throws(
      () =>
        callAssert({
          subject_collection: "days",
          subject_id: "",
          role: "hero",
          scope: "scopeA",
        }),
      (err) => /subject_id/.test(String(err && err.message))
    )
  })

  it("rejects empty collection, empty role, missing subject, and empty scope (error)", () => {
    assert.throws(
      () =>
        callAssert({
          subject_collection: "",
          subject_id: "day3",
          role: "hero",
          scope: "scopeA",
        }),
      (err) => /CAPTION_OF/.test(String(err && err.message))
    )
    assert.throws(
      () =>
        callAssert({
          subject_collection: "days",
          subject_id: "day3",
          role: "",
          scope: "scopeA",
        }),
      (err) => /role/.test(String(err && err.message))
    )
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const afterWrite = require(join(hooksDir, "shared/after_write_lib.js"))
    const missing = {
      findRecordById() {
        throw new Error("missing")
      },
    }
    assert.throws(
      () =>
        afterWrite.assertCaptionSubjectScope(
          missing,
          recordOf({
            subject_collection: "days",
            subject_id: "nope",
            role: "hero",
            scope: "scopeA",
          })
        ),
      (err) => /not found/.test(String(err && err.message))
    )
    assert.throws(
      () =>
        afterWrite.assertCaptionSubjectScope(
          appWithSubject(""),
          recordOf({
            subject_collection: "days",
            subject_id: "day3",
            role: "hero",
            scope: "",
          })
        ),
      (err) => /non-empty scope/.test(String(err && err.message))
    )
    assert.equal(typeof afterWrite.assertCaptionSubjectScope, "function")
  })
})
