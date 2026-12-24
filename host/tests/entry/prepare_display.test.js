/**
 * Prepare rows from the entry pack. The Qt model asserts the same vectors.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { validateAgainstSchema, loadPackSchema } from "../../tools/sync-pack-twin.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const display = require(join(root, "host/pb_hooks/entry/entry_display_lib.js"))
const pack = require(join(root, "host/pb_hooks/entry_rules_pack.js"))
const jsonPack = JSON.parse(readFileSync(join(root, "kit/data/entry_rules/packs/2026.09.1.json"), "utf8"))
const vectors = JSON.parse(readFileSync(join(root, "kit/data/entry_rules/vectors.json"), "utf8"))
const schema = loadPackSchema(join(root, "kit/data/entry_rules"))

describe("prepare display vectors", () => {
  for (const item of vectors.cases) {
    it(item.id + " matches the pack (expected)", () => {
      const rows = display.evaluatePrepare(jsonPack, item)
      assert.deepEqual(rows, item.rows)
      assert.deepEqual(display.evaluatePrepare(pack, item), item.rows)
    })
  }

  it("names country codes on every prepare regime (expected)", () => {
    const codes = {
      canada: ["CA"],
      schengen: [
        "AT",
        "BE",
        "BG",
        "HR",
        "CZ",
        "DK",
        "EE",
        "FI",
        "FR",
        "DE",
        "GR",
        "HU",
        "IS",
        "IT",
        "LV",
        "LI",
        "LT",
        "LU",
        "MT",
        "NL",
        "NO",
        "PL",
        "PT",
        "RO",
        "SK",
        "SI",
        "ES",
        "SE",
        "CH",
      ],
      gibraltar: ["GI"],
    }
    for (const regime of jsonPack.prepare_display.regimes) {
      assert.deepEqual(regime.country_codes, codes[regime.id], regime.id)
    }
  })

  it("refuses a pack with no prepare block (error)", () => {
    const broken = { ...jsonPack }
    delete broken.prepare_display
    assert.match(validateAgainstSchema(broken, schema).issues.join("|"), /prepare_display is missing/)
    assert.equal(validateAgainstSchema(jsonPack, schema).ok, true)
  })

  it("falls back to empty rows when the pack and the input are empty (boundary)", () => {
    assert.deepEqual(display.evaluatePrepare(null, {}), [
      { country: "", requirement_type: "", status: undefined, chip_label: "", details: "" },
    ])
    assert.equal(display.addMonths("2026-10", 6), "")
    assert.equal(display.addMonths("0-1-1", 6), "")
  })

  it("skips hidden and repeated countries and uses the fallback row (boundary)", () => {
    const small = {
      prepare_display: {
        passport: { months_after_trip_end: 6, valid_status: "ok", needed_status: "renew", detail_template: "by {date}" },
        non_regime_countries: ["XX"],
        regimes: [
          {
            match_countries: ["AA"],
            requirement_type: "eta",
            by_nationality: { CA: { status: "none" } },
            non_us_eta: { status: "eta", chip_label: "ETA", details: "apply" },
            default: { status: "visa" },
          },
          { requirement_type: "visa", default: null },
          { match_countries: ["BB"], requirement_type: "visa" },
        ],
        fallback: { requirement_type: "check", status: "ask", chip_label: "?", details: "ask" },
      },
    }
    const rows = (nationality) =>
      display.evaluatePrepare(small, {
        trip_end: "2026-10-12",
        passport_expiry: "2027-05-01",
        nationality,
        countries: ["AA", "aa ", "AA", "", null, "XX", "BB", "ZZ"],
      })
    const us = rows("US")
    assert.equal(us[0].status, "ok")
    assert.equal(us[0].details, "by 2027-04-12")
    assert.deepEqual(us.slice(1).map((r) => r.country + ":" + r.status), ["AA:visa", "aa:ask", "BB:ask", "ZZ:ask"])
    assert.equal(rows("FR")[1].status, "eta")
    assert.equal(rows("CA")[1].status, "none")
    assert.equal(rows(undefined)[1].status, "eta")
    assert.equal(display.evaluatePrepare(small, { trip_end: "2026-10-12", passport_expiry: "2027-03-01" })[0].status, "renew")
  })
  it("adds six months and clamps a short month (boundary)", () => {
    assert.equal(display.addMonths("2026-10-12", 6), "2027-04-12")
    assert.equal(display.addMonths("2026-08-31", 6), "2027-02-28")
    assert.equal(display.addMonths("", 6), "")
  })
})
