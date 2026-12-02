/**
 * Escape deadline seed must plan from the nationality already stored, and must
 * read document watch rules through recordToPlainDoc.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { ESCAPE_PARTY_NATIONALITY } from "../../../kit/data/trips/reference-trip-data.js"
import {
  plainDocsForDeadlines,
  plainTravelersForPlanner,
} from "../../tools/seed-escape-deadlines-lib.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const entry = require(join(root, "host/pb_hooks/entry/entry_rules_lib.js"))
const evalLib = require(join(root, "host/pb_hooks/reminders/reminders_eval_lib.js"))

const STORED = "GB"

function tripScope() {
  return {
    trip: {
      id: "trip1",
      scope: "scopeA",
      scope_id: "scopeA",
      start: "2026-09-26",
      end: "2026-10-12",
    },
    scopes: [{ id: "scopeA", members: ["userK"], trip: "trip1" }],
  }
}

describe("escape deadline seed nationality", () => {
  it("keeps a stored nationality that is not the Escape US constant", () => {
    assert.equal(ESCAPE_PARTY_NATIONALITY, "US")
    const stored = {
      id: "travK",
      user: "userK",
      scope: "scopeD",
      nationality: STORED,
    }
    const plain = plainTravelersForPlanner([stored], ["travK"])
    const { trip, scopes } = tripScope()
    const party = entry.selectTripParty(trip, plain, scopes, {
      allowlistTravelerIds: ["travK"],
    })

    assert.equal(party.length, 1)
    assert.equal(party[0].nationality, STORED)
    assert.notEqual(party[0].nationality, ESCAPE_PARTY_NATIONALITY)
    assert.equal(stored.nationality, STORED)
    assert.equal(
      plain.find((t) => t.id === "travK").nationality,
      STORED
    )
  })

  it("fails when a traveler the deadlines need has no nationality", () => {
    const stored = {
      id: "travEmpty",
      user: "userK",
      scope: "scopeD",
      nationality: "",
    }
    assert.throws(
      () => plainTravelersForPlanner([stored], ["travEmpty"]),
      (err) => {
        assert.match(String(err.message), /travEmpty/)
        assert.equal(stored.nationality, "")
        return true
      }
    )
  })

  it("leaves an unneeded traveler with an empty nationality alone", () => {
    const plain = plainTravelersForPlanner(
      [
        {
          id: "travK",
          user: "userK",
          scope: "scopeD",
          nationality: STORED,
        },
        { id: "travC", user: "userC", scope: "scopeC" },
      ],
      ["travK"]
    )
    assert.equal(plain.find((t) => t.id === "travK").nationality, STORED)
    assert.equal(plain.find((t) => t.id === "travC").nationality, undefined)
    assert.throws(() => plainTravelersForPlanner(null, ["travGone"]), /travGone/)
    assert.deepEqual(plainDocsForDeadlines(null), [])
  })

  it("skips a blank needed id and a missing needed list", () => {
    const stored = {
      id: "travK",
      user: "userK",
      scope: "scopeD",
      nationality: "   ",
    }
    const plain = plainTravelersForPlanner([stored], [""])
    assert.equal(plain[0].nationality, undefined)
    assert.deepEqual(plainTravelersForPlanner([], undefined), [])
  })

  it("reads nationality from a record get()", () => {
    const stored = {
      id: "travK",
      get(name) {
        if (name === "nationality") return "CA"
        if (name === "user") return "userK"
        if (name === "scope") return "scopeD"
        return ""
      },
    }
    const plain = plainTravelersForPlanner([stored], ["travK"])
    assert.equal(plain[0].nationality, "CA")
    assert.equal(stored.nationality, undefined)
  })
})

describe("escape deadline seed documents", () => {
  it("parses a JSON-text watch_rule the way recordToPlainDoc does", () => {
    const watchText = "[180,90,30]"
    const doc = {
      id: "doc1",
      kind: "passport",
      expires_on: "2032-04-15T00:00:00.000Z",
      watch_rule: watchText,
      last_confirmed_on: "2026-01-02",
      traveler: "travK",
      scope: "scopeD",
      issued_on: "2022-04-15",
      issuing_country: "GB",
    }
    const live = {
      id: doc.id,
      get(name) {
        return doc[name]
      },
      collection() {
        return {
          name: "documents",
          fields: {
            getByName(name) {
              if (name !== "watch_rule") throw new Error("no field " + name)
              return { name, type: "json" }
            },
          },
        }
      },
    }
    const [plain] = plainDocsForDeadlines([doc])
    const [fromRecord] = plainDocsForDeadlines([live])
    const shared = evalLib.recordToPlainDoc(live)
    const codes = [...watchText].map((ch) => ch.charCodeAt(0))

    assert.deepEqual(plain.watch_rule, shared.watch_rule)
    assert.deepEqual(fromRecord.watch_rule, shared.watch_rule)
    assert.deepEqual(plain.watch_rule, [180, 90, 30])
    assert.notEqual(plain.watch_rule, watchText)
    assert.notDeepEqual(plain.watch_rule, codes)
  })

  it("keeps a parsed watch_rule array", () => {
    const doc = {
      id: "doc2",
      kind: "passport",
      expires_on: "2032-04-15",
      watch_rule: [50],
      traveler: "travK",
      scope: "scopeD",
    }
    const [plain] = plainDocsForDeadlines([doc])
    assert.deepEqual(plain.watch_rule, [50])
  })
})
