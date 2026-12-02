/**
 * One reader for a stored json column.
 *
 * MEASURED, not assumed. `_work/logs/2026-09-04/sweep-1-1-probe.mjs` served a
 * probe route out of a copy of `host/pb_hooks` and asked the JSVM what
 * `record.get()` hands back for a json column on a live PocketBase 0.39.5:
 *
 *   documents.watch_rule  [180,90,30]      -> [91,49,56,48,44,57,48,44,51,48,93]
 *   packing_plans.item_states {i1:packed}  -> [123,34,105,49,34,58,...,125]
 *
 * Both come back as the BYTES of the JSON text, and `Array.isArray` answers
 * true for them. So a hook that reads a json column and then looks at the value
 * is looking at character codes, and the two ways that goes wrong are both in
 * this tree's history:
 *
 *   - `reminders_eval_lib.recordToPlainDoc` handed `watch_rule` straight to
 *     `reminders_lib.watchOffsets`, which asks `Array.isArray(...) && length`
 *     and then reads each entry as a number of days. A passport watched at
 *     180/90/30 days produced offsets of 93, 91, 57, 56, 51, 49, 48 and 44 -
 *     eight reminders on wrong dates, no error, and every unit test green
 *     because its fixture handed the plain array the server never sends.
 *   - `routes_lib.settleProposed` compared the same bytes against the maps
 *     `conflicts.versions` holds, so no contest on a json column could ever be
 *     settled by agreement.
 *
 * `pack_lib.recordValue` is the one reader now, and the sweep below is what
 * keeps it the one reader. Its blind spot is stated rather than hidden: a read
 * whose field name is a variable cannot be seen from the source text, and a
 * variable-named read is exactly what `recordValue` is for.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync } from "node:fs"
import { createRequire } from "node:module"
import { join, relative } from "node:path"
import { deriveCollectionFields } from "./derive_fields.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const packLib = require(join(root, "host/pb_hooks/shared/pack_lib.js"))
const evalLib = require(join(root, "host/pb_hooks/reminders/reminders_eval_lib.js"))

/** The bytes a live PocketBase hands the JSVM for this value. */
function storedBytes(value) {
  return [...JSON.stringify(value)].map((c) => c.charCodeAt(0))
}

/** A record stand-in whose collection declares `field` as json. */
function jsonRecord(field, stored, type) {
  return {
    id: "r1",
    get: (name) => (name === field ? stored : ""),
    collection: () => ({
      name: "probe",
      fields: {
        getByName(name) {
          if (name !== field) throw new Error("no field " + name)
          return { name: name, type: type || "json" }
        },
      },
    }),
  }
}

describe("pack_lib.recordValue", () => {
  it("reads a json column back as the value it was written as (expected)", () => {
    const record = jsonRecord("watch_rule", storedBytes([180, 90, 30]))
    assert.deepEqual(packLib.recordValue(record, "watch_rule"), [180, 90, 30])
  })

  it("leaves a text column exactly as it is (edge)", () => {
    // Normalizing a text column would parse the label "42" into the number 42
    // and make an equal value compare unequal - the same defect, one column
    // over. The type comes from the collection, never from sniffing the value.
    const record = jsonRecord("label", "42", "text")
    assert.equal(packLib.recordValue(record, "label"), "42")
  })

  it("hands back a stand-in record's plain value untouched (edge)", () => {
    const record = { get: (name) => (name === "item_states" ? { i1: "packed" } : "") }
    assert.deepEqual(packLib.recordValue(record, "item_states"), { i1: "packed" })
  })

  it("answers undefined for something that is not a record (error)", () => {
    assert.equal(packLib.recordValue(null, "watch_rule"), undefined)
    assert.equal(packLib.recordValue({}, "watch_rule"), undefined)
  })

  it("reads an empty json column as null (edge)", () => {
    assert.equal(packLib.recordValue(jsonRecord("watch_rule", ""), "watch_rule"), null)
  })
})

describe("pack_lib.collectionFieldNames", () => {
  it("reads a live FieldsList by index - the reading after_write_lib measured (expected)", () => {
    const col = { fields: [{ name: "scope" }, { name: "rev" }, { name: "item_states" }] }
    assert.deepEqual(packLib.collectionFieldNames(col), ["scope", "rev", "item_states"])
  })

  it("skips an unnamed entry and copies a stand-in fieldNames array (edge)", () => {
    assert.deepEqual(
      packLib.collectionFieldNames({ fieldNames: ["rev", "scope"] }),
      ["rev", "scope"],
      "the copy is the caller's, so a caller that mutates it cannot edit the list"
    )
    assert.deepEqual(packLib.collectionFieldNames({ fields: [null, { name: "rev" }] }), ["rev"])
  })

  it("answers empty for no collection, no fields and a lengthless list (boundary)", () => {
    assert.deepEqual(packLib.collectionFieldNames(null), [])
    assert.deepEqual(packLib.collectionFieldNames({}), [])
    assert.deepEqual(packLib.collectionFieldNames({ fields: null }), [])
  })
})

describe("recordToPlainDoc over a live watch_rule", () => {
  it("carries the offsets the document names (expected)", () => {
    const record = jsonRecord("watch_rule", storedBytes([180, 90, 30]))
    const plain = evalLib.recordToPlainDoc(record)
    assert.deepEqual(
      plain.watch_rule,
      [180, 90, 30],
      "the bytes read as 91, 49, 56 ... days before this was the one reader"
    )
  })
})

/** Every json column name the replayed migrations declare. */
function jsonFieldNames() {
  const { specs } = deriveCollectionFields()
  const names = new Set()
  for (const [, spec] of specs) {
    for (const field of spec.fields) {
      if (field.type === "json") names.add(field.name)
    }
  }
  return [...names].sort()
}

/** Every `.js` under host/pb_hooks, recursively. */
function hookFiles() {
  const base = join(root, "host/pb_hooks")
  const out = []
  const walk = (dir) => {
    for (const entry of readdirSync(dir).sort()) {
      const full = join(dir, entry)
      if (statSync(full).isDirectory()) {
        walk(full)
        continue
      }
      if (entry.endsWith(".js")) out.push(full)
    }
  }
  walk(base)
  return out
}

/**
 * Files allowed to name a json column in a bare `record.get`, each with the
 * reason it may. Empty today, and `pack_lib.js` is deliberately not in it:
 * `recordValue` reads by a field name it was HANDED, so it names no column and
 * the sweep never sees it. A dead entry fails too - an allowlist nobody has to
 * keep true stops meaning anything.
 */
const READERS = {}

describe("a json column is read in exactly one place", () => {
  const names = jsonFieldNames()

  it("finds the json columns to sweep for (expected)", () => {
    assert.ok(names.includes("watch_rule"), "documents.watch_rule")
    assert.ok(names.includes("item_states"), "packing_plans.item_states")
    assert.ok(names.includes("contested_fields"), "the 6.9 flag on every synced row")
    assert.ok(names.length > 20, "the replayed schema declares more than a handful")
  })

  it("finds no bare record.get of one outside the one reader (expected)", () => {
    const offenders = []
    for (const file of hookFiles()) {
      const rel = relative(root, file).split("\\").join("/")
      const text = readFileSync(file, "utf8")
      for (const name of names) {
        for (const quote of ['"', "'"]) {
          const needle = ".get(" + quote + name + quote + ")"
          let at = text.indexOf(needle)
          while (at >= 0) {
            const line = text.slice(0, at).split("\n").length
            offenders.push(rel + ":" + line + " " + needle)
            at = text.indexOf(needle, at + 1)
          }
        }
      }
    }
    const rest = offenders.filter((o) => !READERS[o.split(":")[0]])
    assert.deepEqual(
      rest,
      [],
      "read these through pack_lib.recordValue: a json column comes back as " +
        "the bytes of its JSON text and every look at the value is wrong"
    )
  })

  it("keeps every allowlisted exemption real (error)", () => {
    for (const [file, why] of Object.entries(READERS)) {
      assert.ok(why, file + " has no reason")
      const text = readFileSync(join(root, file), "utf8")
      const reads = names.some(
        (name) =>
          text.includes('.get("' + name + '")') || text.includes(".get('" + name + "')")
      )
      assert.ok(reads, file + " is exempted from a sweep it no longer trips")
    }
  })
})
