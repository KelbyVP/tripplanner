/**
 * The one pack-schema walker. Each kit/data pack carries schema.json, and the
 * walker is what the sync scripts call for structural rules.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readdirSync, readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { loadPackSchema, validateAgainstSchema } from "../../tools/sync-pack-twin.mjs"
import { validatePack as validateTask } from "../../tools/sync-task-policy.mjs"
import { LICENSE_ALLOWED } from "../../tools/sync-artwork-styles.mjs"

const root = repoRoot()
const data = join(root, "kit", "data")

describe("validateAgainstSchema", () => {
  it("accepts a value when the schema is missing (boundary)", () => {
    assert.deepEqual(validateAgainstSchema({ a: 1 }, null), { ok: true, issues: [] })
    assert.equal(validateAgainstSchema(1, { type: "other" }).ok, true)
  })

  it("names a missing object and an unknown placeholder (error)", () => {
    const unnamed = validateAgainstSchema(1, { type: "object" })
    assert.deepEqual(unnamed.issues, [""])
    const hole = validateAgainstSchema(1, { type: "object", missing: "bad {gone}" })
    assert.equal(hole.issues[0], "bad ")
  })

  it("stops at an aborting property and skips an optional one (edge)", () => {
    const schema = {
      type: "object",
      missing: "missing pack",
      properties: {
        keep: { optional: true, type: "string", missing: "keep" },
        stop: { type: "string", minLength: 1, missing: "stop", abort: true },
        later: { type: "string", missing: "later" },
      },
    }
    assert.deepEqual(validateAgainstSchema({}, schema).issues, ["stop"])
    assert.deepEqual(
      validateAgainstSchema({ stop: "ok", later: "x" }, schema).issues,
      []
    )
  })

  it("walks maps, key patterns, and empty stand-ins (expected)", () => {
    const schema = {
      type: "object",
      minProperties: 1,
      empty: "empty",
      keyPattern: "^[a-z]$",
      keyPatternMessage: "bad {key}",
      map: {
        type: "object",
        emptyIfNotObject: true,
        properties: {
          n: { type: "present", missing: "need {key}" },
        },
      },
    }
    assert.deepEqual(validateAgainstSchema({}, schema).issues, ["empty"])
    const bad = validateAgainstSchema({ A: null, b: { n: "" } }, schema)
    assert.ok(bad.issues.includes("bad A"))
    assert.ok(bad.issues.includes("need b"))
    assert.equal(validateAgainstSchema({ a: { n: 0 } }, schema).ok, true)
    assert.deepEqual(
      validateAgainstSchema(null, { type: "present", missing: "gone" }).issues,
      ["gone"]
    )
    assert.deepEqual(validateAgainstSchema([], { type: "object", missing: "no" }).issues, ["no"])
  })

  it("checks strings, integers, and booleans at the edges (boundary)", () => {
    const schema = {
      type: "object",
      properties: {
        label: {
          type: "string",
          trim: true,
          minLength: 1,
          pattern: "^[a-z]+$",
          patternMessage: "pat {json}",
          patternNot: "^z",
          patternNotMessage: "placeholder",
          enum: ["ab"],
          missing: "label {json}",
          enumMessage: "enum {value}",
        },
        flag: { type: "boolean", missing: "flag" },
        count: { type: "integer", missing: "count" },
        floor: { type: "integer", minimum: 1, missing: "floor" },
      },
    }
    const bad = validateAgainstSchema(
      { label: 1, flag: "yes", count: NaN, floor: 1.5 },
      schema
    )
    assert.ok(bad.issues.includes("label 1"))
    assert.ok(bad.issues.includes("flag"))
    assert.ok(bad.issues.includes("count"))
    assert.ok(bad.issues.includes("floor"))
    const word = validateAgainstSchema(
      { label: "  ", flag: true, count: -1, floor: 0 },
      schema
    )
    assert.ok(word.issues.includes("label \"  \""))
    assert.ok(word.issues.includes("count"))
    assert.ok(word.issues.includes("floor"))
    const pattern = validateAgainstSchema(
      { label: "AB", flag: false, count: 0, floor: 1 },
      schema
    )
    assert.ok(pattern.issues.includes('pat "AB"'))
    const placeholder = validateAgainstSchema(
      { label: "zz", flag: true, count: 2, floor: 3 },
      schema
    )
    assert.ok(placeholder.issues.includes("placeholder"))
    const denied = validateAgainstSchema(
      { label: "cd", flag: true, count: 2, floor: 3 },
      schema
    )
    assert.ok(denied.issues.includes("enum cd"))
    assert.equal(
      validateAgainstSchema({ label: "ab", flag: true, count: 0, floor: 1 }, schema).ok,
      true
    )
    assert.ok(
      validateAgainstSchema(
        { label: "ab", flag: true, count: "x", floor: 1 },
        schema
      ).issues.includes("count")
    )
  })

  it("uniques object fields and string items, and aborts a short list (edge)", () => {
    const schema = {
      type: "object",
      properties: {
        rows: {
          type: "array",
          minItems: 1,
          missing: "rows",
          empty: "short",
          abort: true,
          unique: { id: "id {value} twice" },
          items: {
            type: "object",
            missing: "row {index}",
            properties: { id: { type: "string", missing: "id" } },
          },
        },
        open: {
          type: "array",
          unique: { id: "open {value}" },
          items: {
            type: "object",
            missing: "open row",
            properties: { id: { type: "string", missing: "open id" } },
          },
        },
        tags: {
          type: "array",
          missing: "tags",
          uniqueItems: "{name} names {value} twice",
          items: { type: "string", minLength: 1, missing: "blank" },
        },
        bare: { type: "array", missing: "bare" },
      },
    }
    assert.deepEqual(validateAgainstSchema({ rows: [] }, schema).issues, ["short"])
    const rows = validateAgainstSchema(
      {
        name: "plan",
        rows: [{ id: "a" }, { id: "a" }, null, { id: "" }, 4],
        open: [{ id: "" }, { id: 1 }],
        tags: ["x", "x", ""],
        bare: [],
      },
      schema
    )
    assert.ok(rows.issues.includes("id a twice"))
    assert.ok(rows.issues.includes("row 2"))
    assert.ok(rows.issues.includes("plan names x twice"))
    assert.ok(rows.issues.includes("blank"))
    assert.equal(validateAgainstSchema({ rows: "no" }, schema).issues[0], "rows")
    const loose = validateAgainstSchema(
      { tags: 1, bare: ["z", "z"] },
      {
        type: "object",
        properties: {
          tags: { type: "array", missing: "tags" },
          bare: { type: "array", unique: { id: "skip {value}" } },
          word: {
            type: "string",
            abort: true,
            enum: ["a"],
            missing: "word",
          },
        },
      }
    )
    assert.ok(loose.issues.includes("tags"))
    assert.deepEqual(
      validateAgainstSchema("no", {
        type: "string",
        enum: ["a"],
        missing: "word",
      }).issues,
      ["word"]
    )
    assert.deepEqual(
      validateAgainstSchema(1, { type: "string", abort: true, missing: "s" }).issues,
      ["s"]
    )
    assert.deepEqual(
      validateAgainstSchema("z", { type: "string", patternNot: "^z", missing: "pn" }).issues,
      ["pn"]
    )
  })
})

describe("pack schemas", () => {
    const packs = readdirSync(data, { withFileTypes: true })
    .filter((entry) => entry.isDirectory() && existsSync(join(data, entry.name, "packs")))
    .map((entry) => entry.name)

  it("every pack directory has a schema the shipped JSON satisfies (expected)", () => {
    assert.ok(packs.includes("task_policy"))
    for (const name of packs) {
      const dir = join(data, name)
      const schema = loadPackSchema(dir)
      const packDir = join(dir, "packs")
      const file = readdirSync(packDir).find((item) => item.endsWith(".json"))
      const pack = JSON.parse(readFileSync(join(packDir, file), "utf8"))
      const result = validateAgainstSchema(pack, schema)
      assert.equal(result.ok, true, name + " " + result.issues.join("; "))
    }
  })

  it("a null task-policy pack is the schema's missing message (error)", () => {
    const schema = loadPackSchema(join(data, "task_policy"))
    assert.deepEqual(validateTask(null).issues, [schema.missing])
  })

  it("the artwork license enum is the exported allow-list (expected)", () => {
    const schema = loadPackSchema(join(data, "artwork_styles"))
    assert.deepEqual(schema.properties.providers.map.properties.license.enum, LICENSE_ALLOWED)
  })
})
