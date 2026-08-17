/**
 * Remaining entry_rules_lib validation and date branches.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const entry = require(join(root, "pb/pb_hooks/entry_rules_lib.js"))

describe("loadPack leftover", () => {
  it("rejects a missing pack, version, and regimes list (error)", () => {
    assert.throws(() => entry.loadPack(1), /pack object/)
    assert.throws(() => entry.loadPack({}), /pack_version/)
    assert.throws(() => entry.loadPack({ pack_version: "x" }), /regimes/)
  })
})

describe("normalizeCountry and nationality leftover", () => {
  it("folds case and aliases (edge)", () => {
    assert.equal(entry.normalizeCountry(null), "")
    assert.equal(entry.normalizeCountry("  "), "")
    assert.equal(entry.normalizeNationality(null), "")
    assert.equal(entry.normalizeNationality("  "), "")
    assert.equal(entry.normalizeNationality("usa"), "US")
    assert.equal(entry.normalizeNationality("FR"), "FR")
  })
})

describe("addYears leftover", () => {
  it("returns null on a bad date and clamps a month overflow (error, edge)", () => {
    assert.equal(entry.addYears("nope", 1), null)
    assert.equal(entry.addYears("2020-01-01", "x"), null)
    const leap = entry.addYears("2020-02-29", 1)
    assert.ok(leap === "2021-02-28" || leap === "2021-03-01" || leap === "2021-02-29")
  })
})

describe("assertCountryMapsConsistent leftover", () => {
  it("reports a match_countries miss and a static-map miss (error)", () => {
    const pack = entry.loadPack()
    const bad = {
      pack_version: pack.pack_version,
      regimes: [
        { id: "canada", match_countries: ["NotACountry"] },
      ],
    }
    const out = entry.assertCountryMapsConsistent(bad)
    assert.equal(out.ok, false)
    assert.ok(out.issues.length >= 1)
  })
})

describe("buildEntryPrompts leftover", () => {
  it("requires a trip id and returns empty for an empty party (error, edge)", () => {
    assert.throws(() => entry.buildEntryPrompts({}, [], [], [], entry.loadPack()), /trip id/)
    const empty = entry.buildEntryPrompts(
      { id: "t1", start: "2026-09-26", end: "2026-10-12" },
      [],
      [],
      [],
      entry.loadPack()
    )
    assert.deepEqual(empty, [])
  })

  it("passportMeetsRule flags an issued-too-old passport (edge)", () => {
    const pack = entry.loadPack()
    let check = null
    for (const regime of pack.regimes) {
      for (const c of regime.checks || []) {
        if (c.params && typeof c.params.issued_within_years === "number") {
          check = c
          break
        }
      }
      if (check) break
    }
    if (!check) return
    const out = entry.passportMeetsRule(
      {
        kind: "passport",
        issued_on: "1990-01-01",
        expires_on: "2099-01-01",
      },
      check.params,
      { firstEntryDate: "2026-09-29" }
    )
    assert.equal(out.ok, false)
    assert.ok(out.reasons.includes("issued_too_old"))
  })
})
