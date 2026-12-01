/**
 * S18: `cash_planner_lib.js` and `entry_rules_lib.js` are the same program twice.
 *
 * The gap listed the pieces: an `ACTIVE_*_PACK_VERSION` literal, a pack-loading
 * validator, a country map with a case-fold index, a `normalize*` over it, a
 * 1000-character truncation, and a `cmpDate` byte-identical in two more files.
 * Every copy was small enough to sit under the jscpd 20-line floor and large
 * enough to drift, which is how a shape stays duplicated while a duplication
 * gate runs green.
 *
 * `host/pb_hooks/shared/pack_lib.js` is the one home for each of those shapes. These
 * tests hold both callers to it, and hold the shared functions to their own
 * edges.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const packLib = require(join(root, "host/pb_hooks/shared/pack_lib.js"))
const entry = require(join(root, "host/pb_hooks/entry/entry_rules_lib.js"))
const cash = require(join(root, "host/pb_hooks/cash/cash_planner_lib.js"))
const rem = require(join(root, "host/pb_hooks/reminders/reminders_lib.js"))

function sourceOf(file) {
  return readFileSync(join(root, "host/pb_hooks", file), "utf8")
    .split(/\r?\n/)
    .map((line) => line.replace(/\/\/.*$/, ""))
    .filter((line) => !/^\s*[*]/.test(line))
    .join("\n")
}

describe("requirePack is the one pack validator (S18)", () => {
  it("still refuses what each caller refused, in that caller's words (expected)", () => {
    // A falsy override means "use the module's own pack", which is why the
    // object check is reached with a truthy non-object, not with null.
    assert.throws(() => entry.loadPack("pack"), /loadPack: pack object required/)
    assert.throws(() => entry.loadPack({}), /loadPack: pack_version required/)
    assert.throws(
      () => entry.loadPack({ pack_version: "1" }),
      /loadPack: regimes array required/
    )
    assert.throws(() => cash.loadCashPack(7), /loadCashPack: pack object required/)
    assert.throws(() => cash.loadCashPack({}), /loadCashPack: pack_version required/)
    assert.throws(
      () => cash.loadCashPack({ pack_version: "1" }),
      /loadCashPack: countries object required/
    )
    assert.throws(
      () => cash.loadCashPack({ pack_version: "1", countries: {} }),
      /loadCashPack: default_cash_operator number required/
    )
  })

  it("accepts each shipped pack (expected)", () => {
    assert.equal(entry.loadPack().pack_version, entry.ACTIVE_PACK_VERSION)
    assert.equal(cash.loadCashPack().pack_version, cash.ACTIVE_CASH_PACK_VERSION)
  })

  it("names the caller, never this file (edge)", () => {
    assert.throws(
      () => packLib.requirePack(null, { name: "loadWidgetPack" }),
      /loadWidgetPack: pack object required/
    )
    assert.throws(() => packLib.requirePack(null, {}), /loadPack: pack object required/)
    assert.throws(() => packLib.requirePack(null), /loadPack: pack object required/)
  })

  it("checks arrays, objects and numbers, and passes a full pack (boundary)", () => {
    const spec = {
      name: "t",
      arrays: ["rows"],
      objects: ["table"],
      numbers: ["size"],
    }
    const full = { pack_version: "1", rows: [], table: {}, size: 0 }
    assert.equal(packLib.requirePack(full, spec), full)
    assert.throws(() => packLib.requirePack({ ...full, rows: {} }, spec), /rows array/)
    assert.throws(() => packLib.requirePack({ ...full, table: [] }, spec), /table object/)
    assert.throws(() => packLib.requirePack({ ...full, table: null }, spec), /table object/)
    assert.throws(() => packLib.requirePack({ ...full, size: "2" }, spec), /size number/)
    assert.throws(() => packLib.requirePack({ ...full, size: NaN }, spec), /size number/)
    assert.throws(() => packLib.requirePack({ ...full, size: null }, spec), /size number/)
  })
})

describe("one case-fold lookup (S18)", () => {
  it("matches exactly, then folded, then misses (boundary)", () => {
    const map = { Canada: "canada", "UK territory": "gibraltar" }
    assert.equal(packLib.lookupFolded("Canada", map, ""), "canada")
    assert.equal(packLib.lookupFolded("  canada  ", map, ""), "canada")
    assert.equal(packLib.lookupFolded("uk TERRITORY", map, ""), "gibraltar")
    assert.equal(packLib.lookupFolded("Narnia", map, ""), "")
    assert.equal(packLib.lookupFolded("", map, "none"), "none")
    assert.equal(packLib.lookupFolded(null, map, "none"), "none")
  })

  it("builds a folded index of a map (expected)", () => {
    assert.deepEqual(packLib.caseFoldIndex({ Ab: 1, CD: 2 }), { ab: 1, cd: 2 })
    assert.deepEqual(packLib.caseFoldIndex(null), {})
  })

  it("leaves both callers answering as they did (expected)", () => {
    assert.equal(entry.normalizeCountry("portugal"), "schengen")
    assert.equal(entry.normalizeCountry("Narnia"), "")
    assert.equal(cash.normalizeCashCountry("gibraltar"), "UK territory")
    assert.equal(cash.normalizeCashCountry("SPAIN"), "Spain")
    assert.equal(cash.normalizeCashCountry("Narnia"), "")
    assert.equal(cash.normalizeCashCountry(""), "")
  })

  it("keeps neither library building its own folded index (expected)", () => {
    for (const file of ["entry/entry_rules_lib.js", "cash/cash_planner_lib.js"]) {
      assert.equal(
        /toLowerCase\(\)\]\s*=/.test(sourceOf(file)),
        false,
        file + " still builds its own case-fold index"
      )
    }
  })
})

describe("one truncation (S18)", () => {
  it("cuts hard, or with an ellipsis, as each caller did (boundary)", () => {
    const long = new Array(1200).fill("x").join("")
    assert.equal(packLib.truncate(long, 1000).length, 1000)
    assert.equal(packLib.truncate(long, 1000, "...").length, 1000)
    assert.match(packLib.truncate(long, 1000, "..."), /\.\.\.$/)
    assert.equal(packLib.truncate("short", 1000, "..."), "short")
    assert.equal(packLib.truncate(null, 10), "")
  })

  it("cuts exactly at the limit, not one either side (boundary)", () => {
    const exact = new Array(1000).fill("y").join("")
    assert.equal(packLib.truncate(exact, 1000), exact)
    assert.equal(packLib.truncate(exact + "z", 1000).length, 1000)
  })

  it("leaves no library slicing a magic 997 or 1000 (expected)", () => {
    for (const file of [
      "entry/entry_rules_lib.js",
      "cash/cash_planner_lib.js",
      "packing/packing_lib.js",
    ]) {
      assert.equal(
        /slice\(0,\s*(997|1000)\)/.test(sourceOf(file)),
        false,
        file + " still holds its own truncation"
      )
    }
  })
})

describe("one cmpDate (S18)", () => {
  it("is the same function object everywhere it is used (expected)", () => {
    assert.equal(rem.cmpDate, packLib.cmpDate)
    assert.equal(entry.cmpDate, packLib.cmpDate)
  })

  it("orders, ties and puts an empty date first (boundary)", () => {
    assert.equal(packLib.cmpDate("2026-09-26", "2026-09-27"), -1)
    assert.equal(packLib.cmpDate("2026-09-27", "2026-09-26"), 1)
    assert.equal(packLib.cmpDate("2026-09-26", "2026-09-26"), 0)
    assert.equal(packLib.cmpDate("", "2026-09-26"), -1)
  })

  it("leaves no second declaration in the tree (expected)", () => {
    for (const file of ["entry/entry_rules_lib.js", "reminders/reminders_lib.js"]) {
      assert.equal(
        /function\s+cmpDate\s*\(/.test(sourceOf(file)),
        false,
        file + " still declares its own cmpDate"
      )
    }
  })
})

describe("one declared notice shape (S18)", () => {
  it("carries every key the caller supplied (expected)", () => {
    const notice = packLib.makeNotice({
      concern_key: "trip:t1:checkin",
      title: "Online check-in opens",
      module: "timeline",
      deadline: "2026-09-26",
      scope_id: "s1",
      detail: "x",
    })
    assert.equal(notice.concern_key, "trip:t1:checkin")
    assert.equal(notice.deadline, "2026-09-26")
    assert.equal(notice.scope_id, "s1")
    assert.equal(notice.detail, "x")
  })

  it("defaults the two day counts noticeToTaskFields reads (edge)", () => {
    // A literal that omitted one read as deliberate and was not: the task map
    // silently substituted 0 either way, so an omission and a written 0 were
    // indistinguishable in the source.
    const bare = packLib.makeNotice({ concern_key: "k", title: "t", module: "m" })
    assert.equal(bare.remediation_days, 0)
    assert.equal(bare.buffer_days, 0)
    const given = packLib.makeNotice({
      concern_key: "k",
      title: "t",
      module: "m",
      remediation_days: 42,
      buffer_days: 14,
    })
    assert.equal(given.remediation_days, 42)
    assert.equal(given.buffer_days, 14)
  })

  it("refuses a notice that cannot become a task (error)", () => {
    assert.throws(() => packLib.makeNotice({}), /needs concern_key, title, module/)
    assert.throws(() => packLib.makeNotice(), /needs concern_key, title, module/)
    assert.throws(
      () => packLib.makeNotice({ concern_key: "k", module: "m" }),
      /needs title/
    )
  })

  it("copies rather than aliasing the caller's object (boundary)", () => {
    const source = { concern_key: "k", title: "t", module: "m" }
    const notice = packLib.makeNotice(source)
    notice.title = "changed"
    assert.equal(source.title, "t")
    assert.equal(source.remediation_days, undefined)
  })

  it("leaves no bare notice literal in the four libraries (expected)", () => {
    for (const file of [
      "reminders/reminders_lib.js",
      "cash/cash_planner_lib.js",
      "entry/entry_rules_lib.js",
      "packing/packing_lib.js",
    ]) {
      const lines = sourceOf(file).split("\n")
      for (let i = 0; i < lines.length; i++) {
        if (!/^\s*concern_key:/.test(lines[i])) continue
        // noticeToTaskFields reads a notice rather than building one, so the
        // one line that copies the key across is not a literal.
        if (/notice\.concern_key/.test(lines[i])) continue
        const opener = lines.slice(0, i).reverse().find((l) => /\{\s*$/.test(l))
        assert.match(
          opener,
          /makeNotice\(\{\s*$/,
          file + " line " + (i + 1) + " builds a notice without makeNotice"
        )
      }
    }
  })
})
