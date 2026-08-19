/**
 * Seam 2 — ARTWORK_OF to schema (Brief 08).
 * Characterization of T1 strings on live `days` first.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { hasPb, authAdmin } from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))
const lib = require(join(root, "pb/pb_hooks/pipeline/artwork.js"))
const pack = require(join(root, "pb/pb_hooks/artwork_style_pack.js"))
const { RULES } = require(join(root, "pb/pb_hooks/collection_rules.js"))

const T1 = RULES.T1

function fieldNames(col) {
  return (col.fields || []).map((f) => f.name)
}

describe("T1 strings on live days (characterization)", { skip: !hasPb }, () => {
  let days

  before(async () => {
    const pb = await authAdmin()
    days = await pb.collections.getOne("days")
  })

  it("days listRule equals T1", () => {
    assert.equal(days.listRule, T1.listRule)
  })
  it("days viewRule equals T1", () => {
    assert.equal(days.viewRule, T1.viewRule)
  })
  it("days createRule equals T1", () => {
    assert.equal(days.createRule, T1.createRule)
  })
  it("days updateRule equals T1", () => {
    assert.equal(days.updateRule, T1.updateRule)
  })
  it("days deleteRule equals T1", () => {
    assert.equal(days.deleteRule, T1.deleteRule)
  })
})

describe("ARTWORK_OF table", { skip: !hasPb }, () => {
  let schema

  before(async () => {
    const pb = await authAdmin()
    const cols = await pb.collections.getFullList()
    schema = {}
    for (const c of cols) {
      schema[c.name] = {
        fields: fieldNames(c),
        hasScope: fieldNames(c).includes("scope"),
      }
    }
  })

  it("every key names a real collection with a scope field", () => {
    const result = lib.validateArtworkOf(catalog.ARTWORK_OF, schema, pack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })

  it("every facts entry names a real field", () => {
    for (const [name, spec] of Object.entries(catalog.ARTWORK_OF)) {
      for (const fact of spec.facts) {
        assert.ok(
          schema[name].fields.includes(fact),
          name + " missing field " + fact
        )
      }
    }
  })

  it("every roles entry has a recipe in the pack", () => {
    for (const spec of Object.values(catalog.ARTWORK_OF)) {
      for (const role of spec.roles) {
        assert.ok(pack.roles[role], "missing role recipe " + role)
      }
    }
  })

  it("travelers carry likeness_consent and artworks carry input pins", () => {
    assert.ok(schema.travelers.fields.includes("likeness_consent"))
    assert.ok(schema.artworks.fields.includes("source_media"))
    assert.ok(schema.artworks.fields.includes("input_sha256"))
  })

  it("artworks T1 strings equal days T1 strings", async () => {
    const pb = await authAdmin()
    const days = await pb.collections.getOne("days")
    const artworks = await pb.collections.getOne("artworks")
    assert.equal(artworks.listRule, days.listRule)
    assert.equal(artworks.viewRule, days.viewRule)
    assert.equal(artworks.createRule, days.createRule)
    assert.equal(artworks.updateRule, days.updateRule)
    assert.equal(artworks.deleteRule, days.deleteRule)
  })
})

describe("ARTWORK_OF.occasions pin", () => {
  it("names postcard watercolour unique per event (expected)", () => {
    const spec = catalog.ARTWORK_OF.occasions
    assert.ok(spec)
    assert.deepEqual(spec.roles, ["postcard"])
    assert.equal(spec.style, "journal-watercolour")
    assert.deepEqual(spec.subjectKey, ["day", "start", "label"])
    assert.ok(spec.facts.includes("label"))
    assert.equal(spec.facts.includes("kind"), false)
    assert.ok(spec.facts.includes("exposure"))
    assert.ok(spec.facts.includes("dress_code"))
    assert.equal(
      spec.composition,
      "close or mid view of that event filling the frame, setting and weather behind, wide margin of bare paper"
    )
    assert.doesNotMatch(spec.composition, /landmark/)
    assert.doesNotMatch(spec.composition, /low horizon/)
  })
})

describe("validateArtworkOf errors", () => {
  const schema = {
    days: {
      fields: ["place_name", "country", "kind", "date", "scope"],
      hasScope: true,
    },
    occasions: {
      fields: ["day", "start", "label", "kind", "exposure", "dress_code", "scope"],
      hasScope: true,
    },
    places: {
      fields: ["name", "country"],
      hasScope: false,
    },
  }

  it("occasions entry validates against a scoped schema (expected)", () => {
    const table = {
      days: catalog.ARTWORK_OF.days,
      occasions: catalog.ARTWORK_OF.occasions,
    }
    const result = lib.validateArtworkOf(table, schema, pack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })

  it("unknown role fails and names the role (error)", () => {
    const table = {
      days: { ...catalog.ARTWORK_OF.days, roles: ["banner"] },
    }
    const result = lib.validateArtworkOf(table, schema, pack)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /banner/.test(i)), result.issues.join("; "))
  })

  it("empty facts list fails (boundary)", () => {
    const table = {
      days: { ...catalog.ARTWORK_OF.days, facts: [] },
    }
    const result = lib.validateArtworkOf(table, schema, pack)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /facts/.test(i)), result.issues.join("; "))
  })

  it("facts entry that names no field fails (error)", () => {
    const table = {
      days: { ...catalog.ARTWORK_OF.days, facts: ["place_name", "traveler_name"] },
    }
    const result = lib.validateArtworkOf(table, schema, pack)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /traveler_name/.test(i)),
      result.issues.join("; ")
    )
  })

  it("unscoped T5 collection fails and names it (error)", () => {
    const table = {
      places: {
        roles: ["postcard"],
        facts: ["name"],
        aspect: "3:2",
        subjectKey: ["name"],
        style: "journal-watercolour",
      },
    }
    const result = lib.validateArtworkOf(table, schema, pack)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /places/.test(i)), result.issues.join("; "))
  })

  it("two roles both resolve (edge)", () => {
    const table = {
      days: { ...catalog.ARTWORK_OF.days, roles: ["postcard", "card"] },
    }
    const result = lib.validateArtworkOf(table, schema, pack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })

  it("unknown style fails and names the style (error)", () => {
    const table = {
      days: { ...catalog.ARTWORK_OF.days, style: "oil-paint" },
    }
    const result = lib.validateArtworkOf(table, schema, pack)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /oil-paint/.test(i)), result.issues.join("; "))
  })

  it("subjectKey field not on the collection fails (error)", () => {
    const table = {
      days: { ...catalog.ARTWORK_OF.days, subjectKey: ["traveler_name"] },
    }
    const result = lib.validateArtworkOf(table, schema, pack)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /traveler_name/.test(i)),
      result.issues.join("; ")
    )
  })
})

describe("AFTER_WRITE registry", () => {
  const { readFileSync } = require("node:fs")
  const src = readFileSync(join(root, "pb/pb_hooks/dispatch_lib.js"), "utf8")
  const implBlock = src.slice(src.indexOf("var AFTER_WRITE_IMPL"), src.indexOf("function resolveAfterWriteCheck"))
  const implKeys = [...implBlock.matchAll(/^\s+([A-Za-z0-9_]+):/gm)].map((m) => m[1])

  it("every AFTER_WRITE name is an IMPL key (expected)", () => {
    for (const [collection, fnName] of Object.entries(catalog.AFTER_WRITE)) {
      assert.ok(implKeys.includes(fnName), collection + " -> " + fnName)
      assert.ok(
        src.includes("function " + fnName + "("),
        fnName + " has no function"
      )
    }
  })

  it("every IMPL key is named by AFTER_WRITE (expected)", () => {
    const named = new Set(Object.values(catalog.AFTER_WRITE))
    for (const fnName of implKeys) {
      assert.ok(named.has(fnName), fnName + " has no catalog AFTER_WRITE line")
    }
  })
})

describe("assertArtworkSubjectScope role", () => {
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
    const scopeLib = require(join(hooksDir, "dispatch_lib.js"))
    scopeLib.assertArtworkSubjectScope(
      appWithSubject(subjectScope == null ? fields.scope : subjectScope),
      recordOf(fields)
    )
  }

  it("rejects an unknown role (error)", () => {
    assert.throws(
      () =>
        callAssert({
          subject_collection: "days",
          subject_id: "day4",
          role: "banner",
          scope: "scopeA",
        }),
      (err) => /subject spec/.test(String(err && err.message))
    )
  })

  it("rejects a postcard role on a try-on traveler subject (error)", () => {
    assert.throws(
      () =>
        callAssert({
          subject_collection: "travelers",
          subject_id: "trav1",
          role: "postcard",
          scope: "scopeA",
        }),
      (err) => {
        const text = String(err && err.message)
        return /subject spec/.test(text) && !/ARTWORK_OF\[travelers\]/.test(text)
      }
    )
  })

  it("accepts a role in ARTWORK_OF.occasions.roles (expected)", () => {
    assert.doesNotThrow(() =>
      callAssert({
        subject_collection: "occasions",
        subject_id: "occ1",
        role: "postcard",
        scope: "scopeA",
      })
    )
  })

  it("accepts a role in ARTWORK_OF.days.roles (expected)", () => {
    assert.doesNotThrow(() =>
      callAssert({
        subject_collection: "days",
        subject_id: "day4",
        role: "postcard",
        scope: "scopeA",
      })
    )
  })

  it("accepts a try-on role from TRYON_OF.travelers (expected)", () => {
    assert.doesNotThrow(() =>
      callAssert({
        subject_collection: "travelers",
        subject_id: "trav1",
        role: "tryon",
        scope: "scopeA",
      })
    )
  })

  it("rejects a collection outside ARTWORK_OF (error)", () => {
    assert.throws(
      () =>
        callAssert({
          subject_collection: "places",
          subject_id: "p1",
          role: "postcard",
          scope: "scopeA",
        }),
      (err) => /known artwork subject/.test(String(err && err.message))
    )
  })

  it("rejects an empty subject_id (error)", () => {
    assert.throws(
      () =>
        callAssert({
          subject_collection: "days",
          subject_id: "",
          role: "postcard",
          scope: "scopeA",
        }),
      (err) => /subject_id is required/.test(String(err && err.message))
    )
  })

  it("rejects a missing subject row (error)", () => {
    global.__hooks = hooksDir
    global.BadRequestError = BadRequestError
    const scopeLib = require(join(hooksDir, "dispatch_lib.js"))
    const app = {
      findRecordById() {
        throw new Error("missing")
      },
    }
    assert.throws(
      () =>
        scopeLib.assertArtworkSubjectScope(
          app,
          recordOf({
            subject_collection: "days",
            subject_id: "gone",
            role: "postcard",
            scope: "scopeA",
          })
        ),
      (err) => /subject_id not found/.test(String(err && err.message))
    )
  })

  it("rejects empty artwork or subject scope (error)", () => {
    assert.throws(
      () =>
        callAssert(
          {
            subject_collection: "days",
            subject_id: "day4",
            role: "postcard",
            scope: "",
          },
          "scopeA"
        ),
      (err) => /non-empty scope/.test(String(err && err.message))
    )
  })

  it("rejects a scope mismatch (error)", () => {
    assert.throws(
      () =>
        callAssert(
          {
            subject_collection: "days",
            subject_id: "day4",
            role: "postcard",
            scope: "scopeA",
          },
          "scopeB"
        ),
      (err) => /must match subject scope/.test(String(err && err.message))
    )
  })
})
