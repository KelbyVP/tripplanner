/**
 * Seam 2 — CAPTION_OF catalog (Brief 09).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))

const URL = process.env.TP_URL
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
const hasPb = Boolean(URL && EMAIL && PASS)

function fieldNames(col) {
  return (col.fields || []).map((f) => f.name)
}

describe("CAPTION_OF vs ARTWORK_OF", () => {
  it("caption subjectKey is date; artwork stays country+port_name (expected)", () => {
    assert.deepEqual(catalog.CAPTION_OF.days.subjectKey, ["date"])
    assert.deepEqual(catalog.ARTWORK_OF.days.subjectKey, ["country", "port_name"])
    assert.deepEqual(catalog.CAPTION_OF.days.roles, ["hero"])
    assert.equal(catalog.ARTWORK_OF.days.roles.includes("hero"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "captions"), false)
  })

  it("AFTER_WRITE names assertCaptionSubjectScope and every name is an IMPL key (expected)", () => {
    assert.equal(catalog.AFTER_WRITE.captions, "assertCaptionSubjectScope")
    const src = readFileSync(join(root, "pb/pb_hooks/scope_lib.js"), "utf8")
    const implBlock = src.slice(
      src.indexOf("var AFTER_WRITE_IMPL"),
      src.indexOf("function resolveAfterWriteCheck")
    )
    const implKeys = [...implBlock.matchAll(/^\s+([A-Za-z0-9_]+):/gm)].map((m) => m[1])
    for (const [collection, fnName] of Object.entries(catalog.AFTER_WRITE)) {
      assert.ok(implKeys.includes(fnName), collection + " -> " + fnName)
    }
    const named = new Set(Object.values(catalog.AFTER_WRITE))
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
    const { default: PocketBase } = await import("pocketbase")
    const pb = new PocketBase(URL)
    pb.autoCancellation(false)
    await pb.collection("_superusers").authWithPassword(EMAIL, PASS)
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

  it("captions T1 strings equal days T1 strings (expected)", () => {
    assert.equal(captions.listRule, days.listRule)
    assert.equal(captions.viewRule, days.viewRule)
    assert.equal(captions.createRule, days.createRule)
    assert.equal(captions.updateRule, days.updateRule)
    assert.equal(captions.deleteRule, days.deleteRule)
    assert.equal(captions.listRule, RULES.T1.listRule)
  })

  it("pending-only unique index excludes approved and published (expected)", () => {
    const idx = (captions.indexes || []).join("\n")
    assert.match(idx, /idx_captions_pending/)
    assert.match(idx, /status != 'approved'/)
    assert.match(idx, /status != 'published'/)
  })
})

describe("assertCaptionSubjectScope", () => {
  const hooksDir = join(root, "pb/pb_hooks")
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
    const scopeLib = require(join(hooksDir, "scope_lib.js"))
    scopeLib.assertCaptionSubjectScope(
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
    const scopeLib = require(join(hooksDir, "scope_lib.js"))
    const afterWrite = require(join(hooksDir, "after_write_lib.js"))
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
    assert.equal(typeof scopeLib.assertCaptionSubjectScope, "function")
  })
})
