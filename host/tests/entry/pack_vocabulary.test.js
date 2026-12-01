/**
 * S34, first half: entry regimes were a hardcoded branch set.
 *
 * `COUNTRY_TO_REGIME` was a code table the pack had to agree with, and
 * `assertCountryMapsConsistent` existed to check that agreement - which is a
 * gate over a duplication rather than an end to it. `resolveDeadline` held five
 * mode names the pack was free to disagree with, and `isPassportKind` held
 * three check kinds the same way.
 *
 * The pack is the source now: the country map is DERIVED from
 * `regimes[].match_countries`, and the two sets are declared keys the pack
 * validator holds the code to.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { validatePack } from "../../tools/sync-entry-pack.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const entry = require(join(root, "host/pb_hooks/entry/entry_rules_lib.js"))
const pack = require(join(root, "host/pb_hooks/entry_rules_pack.js"))

describe("the country map is derived, not restated (S34)", () => {
  it("holds exactly the pack's match_countries (expected)", () => {
    const fromPack = {}
    for (const regime of pack.regimes) {
      for (const country of regime.match_countries) fromPack[country] = regime.id
    }
    assert.deepEqual(entry.COUNTRY_TO_REGIME, fromPack)
  })

  it("normalizes a country an OVERRIDE pack declares (expected)", () => {
    // The old static map ignored the pack it was handed, so an override pack's
    // countries normalized to "" and resolveRegimeVisits saw no visit at all.
    const override = {
      pack_version: "test",
      sources: [],
      regimes: [
        { id: "atlantis", label: "Atlantis", match_countries: ["Atlantis"], checks: [] },
      ],
      deadline_modes: pack.deadline_modes,
      check_kinds: pack.check_kinds,
      passport_check_kinds: pack.passport_check_kinds,
    }
    assert.equal(entry.normalizeCountry("Atlantis", override), "atlantis")
    assert.equal(entry.normalizeCountry("atlantis", override), "atlantis")
    assert.equal(entry.normalizeCountry("Canada", override), "")
  })

  it("still folds case and rejects an unknown country (boundary)", () => {
    assert.equal(entry.normalizeCountry("portugal"), "schengen")
    assert.equal(entry.normalizeCountry("  Spain  "), "schengen")
    assert.equal(entry.normalizeCountry("Narnia"), "")
    assert.equal(entry.normalizeCountry(""), "")
    assert.equal(entry.normalizeCountry(null), "")
  })
})

describe("deadline modes and passport kinds are pack keys (S34)", () => {
  it("declares a resolver for every mode the pack names (expected)", () => {
    assert.deepEqual(
      Object.keys(entry.DEADLINE_RESOLVERS).sort(),
      [...pack.deadline_modes].sort()
    )
  })

  it("resolves each declared mode (expected)", () => {
    const trip = { start: "2026-09-26", end: "2026-10-12" }
    const visit = { firstEntryDate: "2026-09-29", lastExitDate: "2026-10-05" }
    const check = { deadline_offset_days: 30 }
    assert.equal(entry.resolveDeadline("first_regime_entry", trip, visit, check), "2026-09-29")
    assert.equal(entry.resolveDeadline("trip_start", trip, visit, check), "2026-09-26")
    assert.equal(entry.resolveDeadline("trip_end", trip, visit, check), "2026-10-12")
    assert.equal(entry.resolveDeadline("area_exit", trip, visit, check), "2026-10-05")
    assert.equal(
      entry.resolveDeadline("trip_start_minus_days", trip, visit, check),
      "2026-08-27"
    )
  })

  it("throws on a mode the pack does not declare (error)", () => {
    assert.throws(
      () => entry.resolveDeadline("whenever", {}, {}, {}),
      /unknown deadline_mode/
    )
  })

  it("reads passport check kinds from the pack (expected)", () => {
    for (const kind of pack.passport_check_kinds) {
      assert.equal(entry.isPassportKind(kind), true, kind)
    }
    assert.equal(entry.isPassportKind("travel_auth"), false)
    assert.equal(entry.isPassportKind(""), false)
  })

  it("keeps passport kinds a subset of the declared check kinds (edge)", () => {
    for (const kind of pack.passport_check_kinds) {
      assert.ok(pack.check_kinds.indexOf(kind) >= 0, kind)
    }
  })

  it("spells neither set out in the library (expected)", () => {
    const text = readFileSync(join(root, "host/pb_hooks/entry/entry_rules_lib.js"), "utf8")
      .split(/\r?\n/)
      .map((line) => line.replace(/\/\/.*$/, ""))
      .filter((line) => !/^\s*[*]/.test(line))
      .join("\n")
    for (const kind of pack.passport_check_kinds) {
      assert.equal(
        text.indexOf('"' + kind + '"') >= 0,
        false,
        kind + " is still spelled in entry_rules_lib.js"
      )
    }
  })
})

describe("the pack validator holds the new keys (S34)", () => {
  const clone = (v) => JSON.parse(JSON.stringify(v))
  const issuesFor = (mutate) => {
    const copy = clone(pack)
    mutate(copy)
    return validatePack(copy).issues
  }

  it("accepts the shipped pack (expected)", () => {
    assert.deepEqual(validatePack(pack).issues, [])
  })

  it("refuses a check whose deadline_mode is not declared (error)", () => {
    assert.match(
      issuesFor((p) => {
        p.regimes[0].checks[0].deadline_mode = "whenever"
      }).join("|"),
      /deadline_mode whenever/
    )
  })

  it("refuses a check whose kind is not declared (error)", () => {
    assert.match(
      issuesFor((p) => {
        p.regimes[0].checks[0].kind = "vibes"
      }).join("|"),
      /kind vibes/
    )
  })

  it("refuses a country two regimes both claim (error)", () => {
    assert.match(
      issuesFor((p) => {
        p.regimes[1].match_countries.push("Canada")
      }).join("|"),
      /Canada is claimed by/
    )
  })

  it("refuses a regime with no countries and a passport kind outside check_kinds (error)", () => {
    assert.match(
      issuesFor((p) => {
        p.regimes[0].match_countries = []
      }).join("|"),
      /canada names no match_countries/
    )
    assert.match(
      issuesFor((p) => {
        p.passport_check_kinds = ["not_a_kind"]
      }).join("|"),
      /passport_check_kinds names not_a_kind/
    )
  })

  it("refuses an emit_when the pack does not declare (error)", () => {
    assert.match(
      issuesFor((p) => {
        p.regimes[0].checks[0].emit_when = "vibes"
      }).join("|"),
      /emit_when vibes is not declared/
    )
  })

  it("refuses drift in EITHER direction between pack and code (error)", () => {
    assert.match(
      issuesFor((p) => {
        p.deadline_modes = p.deadline_modes.concat(["never"])
      }).join("|"),
      /deadline_mode never has no resolver/
    )
    assert.match(
      issuesFor((p) => {
        p.deadline_modes = ["trip_start"]
      }).join("|"),
      /entry_rules_lib holds a resolver for deadline_mode trip_end/
    )
    assert.match(
      issuesFor((p) => {
        p.emit_conditions = []
      }).join("|"),
      /emit_conditions is missing or empty/
    )
    assert.match(
      issuesFor((p) => {
        p.emit_conditions = ["never_ever"]
      }).join("|"),
      /emit_condition never_ever has no predicate/
    )
  })

  it("refuses a trip_meta check with a bad mode (edge)", () => {
    assert.match(
      issuesFor((p) => {
        p.trip_meta_checks[0].deadline_mode = "whenever"
      }).join("|"),
      /trip_meta\..* deadline_mode whenever is not declared/
    )
  })

  it("refuses a missing enumeration outright (error)", () => {
    assert.deepEqual(validatePack(null).issues, ["missing pack"])
    assert.match(issuesFor((p) => { delete p.deadline_modes }).join("|"), /deadline_modes/)
    assert.match(issuesFor((p) => { delete p.check_kinds }).join("|"), /check_kinds/)
    assert.match(issuesFor((p) => { delete p.regimes }).join("|"), /regimes/)
  })
})

describe("emitConditionMet (S34)", () => {
  it("emits when no condition is named (expected)", () => {
    assert.equal(entry.emitConditionMet({}, {}), true)
    assert.equal(entry.emitConditionMet({ emit_when: "" }, {}), true)
  })

  it("applies the named predicate (expected)", () => {
    const regime = {
      checks: [{ params: { issued_within_years: 10 } }],
    }
    assert.equal(
      entry.emitConditionMet({ emit_when: "issue_date_missing" }, { regime: regime }),
      true
    )
    assert.equal(
      entry.emitConditionMet(
        { emit_when: "issue_date_missing" },
        { regime: regime, passport: { issued_on: "2020-01-01" } }
      ),
      false
    )
    assert.equal(
      entry.emitConditionMet(
        { emit_when: "issue_date_missing" },
        { regime: { checks: [] } }
      ),
      false
    )
  })

  it("throws on a condition with no predicate (error)", () => {
    assert.throws(
      () => entry.emitConditionMet({ emit_when: "vibes" }, {}),
      /unknown emit_when/
    )
  })
})

describe("isNonRegimeCountry (S34)", () => {
  it("reads the pack, folds case and rejects an empty value (boundary)", () => {
    assert.equal(entry.isNonRegimeCountry("USA"), true)
    assert.equal(entry.isNonRegimeCountry("  usa "), true)
    assert.equal(entry.isNonRegimeCountry("Canada"), false)
    assert.equal(entry.isNonRegimeCountry(""), false)
    assert.equal(entry.isNonRegimeCountry(null), false)
    assert.equal(
      entry.isNonRegimeCountry("Atlantis", { non_regime_countries: ["Atlantis"] }),
      true
    )
  })
})
