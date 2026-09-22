/**
 * The Today diary paints fixture occasions. Those rows must be the ship's
 * program (breakfast, gangway, all aboard, dinner), not invented personal
 * calendar events. Kelby puts his own events on the calendar; the fixture
 * must not invent them "for demo."
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readdirSync, readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()

const FORBIDDEN = [
  /old town walk/i,
  /market at the pier/i,
  /pool\s*\/\s*open deck/i,
  /pool open deck/i,
]

function blobOf(occ) {
  return [occ.name, occ.note, occ.detail, occ.title, occ.label]
    .filter((v) => typeof v === "string")
    .join("\n")
}

function hits(text) {
  return FORBIDDEN.filter((re) => re.test(text)).map((re) => re.source)
}

function topLevelFixtureFiles() {
  const dir = join(root, "client", "fixtures")
  return readdirSync(dir)
    .filter((name) => name.endsWith(".json"))
    .map((name) => join(dir, name))
}

describe("fixture diary does not invent personal events", () => {
  it("paints no Old Town walk, Market at the Pier, or Pool Open Deck (expected)", () => {
    const offenders = []
    for (const path of topLevelFixtureFiles()) {
      const trip = JSON.parse(readFileSync(path, "utf8"))
      const days = Array.isArray(trip.days) ? trip.days : []
      for (const day of days) {
        const occasions = Array.isArray(day.occasions) ? day.occasions : []
        for (const occ of occasions) {
          const found = hits(blobOf(occ))
          if (found.length) {
            offenders.push(
              `${path} day ${day.date || day.dayNumber} ${JSON.stringify(occ.name)} matches ${found.join(",")}`
            )
          }
        }
      }
    }
    assert.deepEqual(offenders, [])
  })

  it("look-lock Today record names the same honest list (expected)", () => {
    const record = JSON.parse(
      readFileSync(join(root, "client", "docs", "look-lock", "today-fixture.json"), "utf8")
    )
    const names = Array.isArray(record.occasions) ? record.occasions : []
    const offenders = names.filter((name) => hits(String(name)).length)
    assert.deepEqual(offenders, [])
  })
})
