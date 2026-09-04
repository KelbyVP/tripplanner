/**
 * The exporter stamps occasion keys into the fixture. TDD step 2.8, gap C41.
 *
 * WHAT WAS WRONG
 * --------------
 * `loadFixtureKeys` validated `occ.artworkKey` and `stampFixtureArtworkKeys`
 * wrote only `day.artworkKey`, so the exporter checked a key it had no way to
 * produce. Two defects, not one:
 *
 *   1. Nothing stamped an occasion. The client's offline path reads
 *      `occasion.artworkKey` off the fixture (TodayViewModel.cpp), so an
 *      occasion plate could only ever be hand-written into the fixture and
 *      would then be validated against a bundle it did not come from.
 *   2. The validator looked in the wrong place. It read `json.occasions` at the
 *      fixture root, and every occasion in `client/fixtures/escape_day6.json`
 *      is nested under `days[].occasions[]`. It has therefore never seen a
 *      single real occasion row.
 *
 * The map is built the way the hook builds the key - through
 * `promptLib.subjectKey` and the live `ARTWORK_OF.occasions` row, never a
 * second derivation - which is only possible because step 2.7 made that key
 * content. The fixture side matches on the day's date plus the slugged event
 * name, and refuses to stamp an ambiguous pair rather than pick one.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, writeFileSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"

import {
  loadFixtureKeys,
  occasionKeyMap,
  stampFixtureArtworkKeys,
} from "../../tools/export-artwork-bundle-lib.mjs"

const pbDays = [
  { id: "day3", date: "2026-09-28", country: "Canada", place_name: "Halifax", kind: "port" },
  { id: "day4", date: "2026-09-29", country: "Canada", place_name: "Sydney", kind: "port" },
]

const pbOccasions = [
  { id: "occ1", day: "day3", start: "07:30", label: "Breakfast" },
  { id: "occ2", day: "day3", start: "10:00", label: "Old Town walk" },
  { id: "occ3", day: "day4", start: "07:30", label: "Breakfast" },
]

const artworks = [
  {
    status: "published",
    subject_key: "occasions:2026-09-28/10-00/old-town-walk",
    bundle_key: "occ-old-town-walk",
    role: "postcard",
  },
  {
    status: "approved",
    subject_key: "occasions:2026-09-28/07-30/breakfast",
    bundle_key: "occ-halifax-breakfast",
    role: "postcard",
  },
]

describe("occasionKeyMap", () => {
  it("keys a published occasion plate by day date and event name (expected)", () => {
    const map = occasionKeyMap(pbDays, pbOccasions, artworks)
    assert.equal(map["2026-09-28|old-town-walk"], "occ-old-town-walk")
    assert.equal(map["2026-09-28|breakfast"], "occ-halifax-breakfast")
  })

  it("leaves an occasion with no rendered plate out of the map (edge)", () => {
    const map = occasionKeyMap(pbDays, pbOccasions, artworks)
    assert.equal(map["2026-09-29|breakfast"], undefined)
  })

  it("skips an occasion whose day row is missing (boundary)", () => {
    const map = occasionKeyMap(
      pbDays,
      [{ id: "orphan", day: "day-gone", start: "07:30", label: "Breakfast" }],
      artworks
    )
    assert.deepEqual(map, {})
  })

  it("refuses an ambiguous pair rather than picking one (error)", () => {
    // Two events with the same name at different times on one day cannot be
    // told apart from the fixture, which carries a name and a printed clock
    // and no id. Stamping either one would put a plate on the wrong row.
    const both = pbOccasions.concat([
      { id: "occ4", day: "day3", start: "18:30", label: "Old Town walk" },
    ])
    const withSecond = artworks.concat([
      {
        status: "published",
        subject_key: "occasions:2026-09-28/18-30/old-town-walk",
        bundle_key: "occ-evening-walk",
        role: "postcard",
      },
    ])
    const map = occasionKeyMap(pbDays, both, withSecond)
    assert.equal("2026-09-28|old-town-walk" in map, false)
    // The unambiguous rows on the same day are unaffected.
    assert.equal(map["2026-09-28|breakfast"], "occ-halifax-breakfast")
  })

  it("answers an empty map for empty input (boundary)", () => {
    assert.deepEqual(occasionKeyMap([], [], []), {})
    assert.deepEqual(occasionKeyMap(null, null, null), {})
  })
})

describe("stampFixtureArtworkKeys stamps nested occasions", () => {
  const fixture = {
    label: "design fixture - not sync",
    days: [
      {
        date: "2026-09-28",
        occasions: [
          { time: "7:30 AM", name: "Breakfast" },
          { time: "10:00 AM", name: "Old Town walk" },
        ],
      },
      { date: "2026-09-29", occasions: [{ time: "7:30 AM", name: "Breakfast" }] },
    ],
  }

  it("writes occasion keys and leaves the input untouched (expected)", () => {
    const frozen = JSON.parse(JSON.stringify(fixture))
    const map = occasionKeyMap(pbDays, pbOccasions, artworks)
    const stamped = stampFixtureArtworkKeys(fixture, {}, map)
    assert.deepEqual(fixture, frozen)
    assert.equal(stamped.days[0].occasions[0].artworkKey, "occ-halifax-breakfast")
    assert.equal(stamped.days[0].occasions[1].artworkKey, "occ-old-town-walk")
  })

  it("leaves an occasion with no plate unstamped rather than empty (edge)", () => {
    const stamped = stampFixtureArtworkKeys(
      fixture,
      {},
      occasionKeyMap(pbDays, pbOccasions, artworks)
    )
    assert.equal("artworkKey" in stamped.days[1].occasions[0], false)
  })

  it("keeps a day with no occasions array intact (boundary)", () => {
    const stamped = stampFixtureArtworkKeys(
      { days: [{ date: "2026-09-28" }] },
      {},
      { "2026-09-28|breakfast": "occ-halifax-breakfast" }
    )
    assert.equal(stamped.days[0].occasions, undefined)
  })

  it("still stamps day keys when no occasion map is given (expected)", () => {
    const stamped = stampFixtureArtworkKeys(
      { days: [{ date: "2026-09-28" }] },
      { "2026-09-28": "day4-halifax" }
    )
    assert.equal(stamped.days[0].artworkKey, "day4-halifax")
  })
})

describe("loadFixtureKeys reads occasions where they actually live", () => {
  it("returns nested day occasion keys as well as day keys (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-fix-occ-"))
    try {
      const p = join(dir, "fixture.json")
      writeFileSync(
        p,
        JSON.stringify({
          artworkKey: "root-key",
          days: [
            {
              date: "2026-09-28",
              artworkKey: "day4-halifax",
              occasions: [
                { name: "Breakfast", artworkKey: "occ-halifax-breakfast" },
                { name: "Ashore" },
              ],
            },
          ],
          occasions: [{ artworkKey: "occ-root-level" }],
        })
      )
      assert.deepEqual(loadFixtureKeys(p), [
        "root-key",
        "day4-halifax",
        "occ-halifax-breakfast",
        "occ-root-level",
      ])
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})
