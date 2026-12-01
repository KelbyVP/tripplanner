/**
 * Gap C43, TDD Phase G step G.6.
 *
 * Six hook libraries decided behavior by SPELLING a cruise day kind:
 *
 *   cash_planner_lib.js:119,245   `kind !== "port" && kind !== "disembark"`
 *   timeline_lib.js:288           `kind === "port" || "embark" || "disembark"`
 *   caption_lib.js:95,160,235,    `kind === "sea"` in five places plus a
 *                 253,255,424,676  four-name slot list
 *
 * A road trip's days are `drive` and `rest`, and every one of those tests reads
 * false on them, so the trip got no cash plan, no country requirement, and a
 * place line that said "on holiday". The failure is silent in all three: a
 * skipped day looks exactly like a day with nothing to do.
 *
 * `day_kind_lib.js` is now the one author of what a kind means, and this file
 * pins the behavior the flags have to produce - on the cruise vocabulary (the
 * three branches, unchanged) AND on the road-trip vocabulary the branches never
 * reached. The last describe is the structural half: no hook file may compare a
 * day kind against a literal again.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { readFileSync, readdirSync } from "node:fs"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const pack = require(join(root, "host/pb_hooks/vocabulary_pack.js"))
const dayKinds = require(join(root, "host/pb_hooks/shared/day_kind_lib.js"))
const cash = require(join(root, "host/pb_hooks/cash/cash_planner_lib.js"))
const timeline = require(join(root, "host/pb_hooks/shared/timeline_lib.js"))
const caption = require(join(root, "host/pb_hooks/assets/caption_lib.js"))
const walkRequest = await import(
  "file://" + join(root, "host/tools/walk-request-lib.mjs").split("\\").join("/")
)

describe("the cash plan follows spends_local_cash, not a port name (G.6)", () => {
  it("still counts the cruise days it counted before (expected)", () => {
    const map = cash.cashDaysByCountry([
      { kind: "port", country: "Spain" },
      { kind: "disembark", country: "Spain" },
      { kind: "sea", country: "Spain" },
      { kind: "embark", country: "USA" },
    ])
    assert.deepEqual(map, { Spain: 2 })
  })

  it("counts a road trip's driving and rest days (expected)", () => {
    const map = cash.cashDaysByCountry([
      { kind: "drive", country: "USA" },
      { kind: "rest", country: "USA" },
      { kind: "drive", country: "Canada" },
    ])
    assert.deepEqual(map, { USA: 2, Canada: 1 })
  })

  it("skips a kind the vocabulary does not declare (error)", () => {
    assert.deepEqual(cash.cashDaysByCountry([{ kind: "bicycle", country: "USA" }]), {})
  })
})

describe("a day that stays in one place needs a country (G.6)", () => {
  it("still refuses the three cruise kinds without one (expected)", () => {
    for (const kind of ["port", "embark", "disembark"]) {
      const r = timeline.validateDay({ date: "2026-09-28", kind })
      assert.ok(
        r.errors.includes("day should have country"),
        kind + " no longer needs a country"
      )
    }
  })

  it("refuses a rest day without one (expected)", () => {
    const r = timeline.validateDay({ date: "2026-09-28", kind: "rest" })
    assert.ok(r.errors.includes("day should have country"))
  })

  it("asks nothing of a day spent moving (boundary)", () => {
    for (const kind of ["sea", "drive"]) {
      const r = timeline.validateDay({ date: "2026-09-28", kind })
      assert.ok(r.ok, kind + " day was refused for having no country")
    }
  })
})

describe("a gap in the calendar is filled by the trip kind (G.6)", () => {
  it("still fills a cruise gap with a sea day (expected)", () => {
    const filled = timeline.expandCalendar("2026-09-26", "2026-09-28", [
      { date: "2026-09-26", kind: "embark", country: "USA" },
    ], "cruise")
    assert.deepEqual(filled.map((d) => d.kind), ["embark", "sea", "sea"])
  })

  it("fills a road-trip gap with a driving day (expected)", () => {
    const filled = timeline.expandCalendar("2026-09-26", "2026-09-27", [], "road")
    assert.deepEqual(filled.map((d) => d.kind), ["drive", "drive"])
  })

  it("falls back to the declared default trip kind (error)", () => {
    const fallback = pack.trip_kind_defaults[pack.default_trip_kind].gap_day_kind
    assert.equal(dayKinds.gapKindFor("hot air balloon"), fallback)
    assert.equal(dayKinds.gapKindFor(undefined), fallback)
    assert.deepEqual(
      timeline.expandCalendar("2026-09-26", "2026-09-26", []).map((d) => d.kind),
      [fallback]
    )
  })

  it("names a gap kind the vocabulary declares, for every trip kind (boundary)", () => {
    for (const type of pack.trip_kinds) {
      assert.ok(
        pack.day_kinds.indexOf(dayKinds.gapKindFor(type)) >= 0,
        type + " fills its gaps with a day kind no column can hold"
      )
    }
  })
})

describe("caption reads is_moving, not the word sea (G.6)", () => {
  const driveDays = [
    { id: "d1", date: "2026-09-26", kind: "drive", place_name: "Route 66" },
    { id: "d2", date: "2026-09-27", kind: "drive", place_name: "Route 66" },
    { id: "d3", date: "2026-09-28", kind: "rest", place_name: "Flagstaff", country: "USA" },
  ]

  it("counts a run of driving days the way it counts a crossing (expected)", () => {
    assert.deepEqual(caption.passageRun(driveDays[1], driveDays), {
      index: 2,
      length: 2,
    })
    assert.deepEqual(caption.passageRun(driveDays[2], driveDays), {
      index: 0,
      length: 0,
    })
  })

  it("gives a moving day its passage name (expected)", () => {
    const ctx = caption.deriveContext({ row: driveDays[0], siblingDays: driveDays })
    assert.equal(ctx.passage_name, "Route 66")
    assert.equal(ctx.passage_run_length, 2)
    assert.equal(ctx.slot, "drive")
  })

  it("gives a day at a place no passage name (boundary)", () => {
    const ctx = caption.deriveContext({ row: driveDays[2], siblingDays: driveDays })
    assert.equal(ctx.passage_name, "")
    assert.equal(ctx.slot, "rest")
  })

  it("names the conveyance rather than a port when moving (expected)", () => {
    assert.equal(
      caption.placeLine({ kind: "drive", place_name: "", country: "USA" }, []),
      "USA"
    )
    assert.equal(
      caption.placeLine({ kind: "drive", place_name: "Route 66", country: "USA" }, []),
      "Route 66"
    )
    // The cruise reading is unchanged: a sea day with no name reads "at sea",
    // which is the voice pack's phrase for a nameless passage.
    assert.equal(caption.placeLine({ kind: "sea", place_name: "", country: "" }, []), "at sea")
  })

  it("falls back to a declared slot for a kind the voice pack skips (error)", () => {
    const voice = caption.loadVoice()
    assert.ok(voice.default_slot, "the voice pack declares no default slot")
    assert.equal(caption.slotOf("bicycle"), voice.default_slot)
  })

  it("declares a slot for every day kind (boundary)", () => {
    // A kind with no slot row reads as the default slot, so a road trip would
    // be captioned in the cruise voice without anything going red.
    assert.deepEqual(
      Object.keys(caption.loadVoice().slots).sort(),
      [...pack.day_kinds].sort()
    )
  })
})

/**
 * The structural half. A behavior test proves the ten sites that existed are
 * gone; it says nothing about the eleventh someone writes next week, which is
 * how six libraries acquired the same branch in the first place.
 *
 * The sweep is on COMPARISONS against a day-kind literal, which is the exact
 * shape the vocabulary-copy sweep in `vocabulary_twin.test.js` deliberately
 * strips out before it looks - so the two guards are complements, not a second
 * copy of one.
 */
const COMPARISON = /[!=]==?\s*['"]([a-z_]+)['"]|['"]([a-z_]+)['"]\s*[!=]==?/g

/**
 * Files allowed to compare a day kind, each with its reason. An entry that
 * names a file which no longer compares one fails too.
 */
const COMPARE_ALLOW = {}

/**
 * Both halves of the server, not just the hooks.
 *
 * The first cut of this sweep read `host/pb_hooks` only, because C43's census
 * named six hook libraries. `host/tools/walk-request-lib.mjs` held two more -
 * `kind !== "port"` and a `=== "port"` filter, with a header paragraph
 * explaining that the tool owns that branch on purpose - and neither the census
 * nor the guard could see them. A tool decides what reaches the queue exactly
 * the way a hook decides what reaches a row, so a day-kind branch in one is the
 * same defect as a day-kind branch in the other.
 */
const SWEPT = ["host/pb_hooks", "host/tools"]

function sourceFiles() {
  const out = []
  for (const base of SWEPT) {
    const walk = (dir, prefix) => {
      for (const entry of readdirSync(dir, { withFileTypes: true })) {
        if (entry.isDirectory()) {
          walk(join(dir, entry.name), prefix + entry.name + "/")
          continue
        }
        if (/\.(js|mjs)$/.test(entry.name)) out.push(base + "/" + prefix + entry.name)
      }
    }
    walk(join(root, base), "")
  }
  return out.sort()
}

/**
 * Day kinds that only a day kind can be. `drive` is also a `segments.kind`
 * value and `rest` is a plain English word, so comparing against either says
 * nothing on its own; the four cruise words are unambiguous and they are the
 * ones C43 named.
 */
const UNAMBIGUOUS = ["port", "sea", "embark", "disembark"]

function comparesADayKind(text) {
  const hits = []
  const lines = text.split(/\r?\n/)
  for (let i = 0; i < lines.length; i++) {
    // A generated pack twin is data; a comment is not code.
    const line = lines[i].replace(/\/\/.*$/, "").replace(/^\s*\*.*$/, "")
    let m
    COMPARISON.lastIndex = 0
    while ((m = COMPARISON.exec(line))) {
      const value = m[1] || m[2]
      if (UNAMBIGUOUS.indexOf(value) >= 0) hits.push(i + 1 + ": " + lines[i].trim())
    }
  }
  return hits
}

describe("no hook or tool file branches on a day-kind name (C43)", () => {
  const offenders = new Map()
  for (const file of sourceFiles()) {
    const hits = comparesADayKind(readFileSync(join(root, file), "utf8"))
    if (hits.length) offenders.set(file, hits)
  }

  it("finds only allowlisted comparisons (expected)", () => {
    const unlisted = [...offenders.keys()].filter(
      (f) => !Object.prototype.hasOwnProperty.call(COMPARE_ALLOW, f)
    )
    assert.deepEqual(
      unlisted.map((f) => f + " -> " + offenders.get(f).join(" | ")),
      [],
      "these hook files decide behavior by spelling a day kind instead of " +
        "reading day_kind_lib.js"
    )
  })

  it("keeps no dead allowlist entry (edge)", () => {
    for (const file of Object.keys(COMPARE_ALLOW)) {
      assert.ok(offenders.has(file), file + " is allowlisted but compares no day kind")
    }
  })

  it("would catch a comparison planted in a subdirectory (boundary)", () => {
    // The vocabulary sweep was non-recursive on its first cut and the engine
    // modules under pipeline/ are where a day-kind branch would land next.
    assert.ok(sourceFiles().includes("host/pb_hooks/pipeline/enqueue.js"))
    assert.deepEqual(comparesADayKind('if (row.kind === "port") return 1'), [
      '1: if (row.kind === "port") return 1',
    ])
    assert.deepEqual(comparesADayKind('// kind === "port" once decided this'), [])
    assert.deepEqual(comparesADayKind('if (seg.kind === "drive") return 1'), [])
    // A single-quoted copy is the same branch. The first cut of the regex read
    // double quotes only, and every .mjs under host/tools is free to use either.
    assert.deepEqual(comparesADayKind("if (d.kind === 'sea') return 1"), [
      "1: if (d.kind === 'sea') return 1",
    ])
  })

  it("sweeps the tools as well as the hooks (boundary)", () => {
    const files = sourceFiles()
    assert.ok(files.includes("host/tools/walk-request-lib.mjs"))
    assert.ok(files.includes("host/tools/lib/row-order.mjs"))
  })

  it("gates walk requests on the deadline flag, not the word port (G.6)", () => {
    // Walk minutes exist to get a traveler back before a deadline, so
    // `has_departure_deadline` is the fact the tool needs. On the cruise
    // vocabulary that is exactly `port` - the eligible set is unchanged - and a
    // trip kind whose pack declares a second deadline day gets walk minutes
    // with no edit here.
    const admitted = pack.day_kinds.filter(
      (kind) => walkRequest.eligibleDays([{ id: "d", kind }]).length === 1
    )
    const flagged = pack.day_kinds.filter((kind) => dayKinds.hasDepartureDeadline(kind))
    assert.deepEqual(admitted, flagged)
    assert.deepEqual(flagged, ["port"])
    for (const kind of ["embark", "disembark", "rest", "drive", "sea"]) {
      const r = walkRequest.walkEligibility({ id: "d", kind })
      assert.equal(r.ok, false, kind + " was admitted to the walk queue")
      assert.ok(
        !/port call/.test(r.error),
        kind + " is refused by spelling: " + r.error
      )
    }
  })

  it("keeps the flag reader itself free of the words (boundary)", () => {
    const text = readFileSync(join(root, "host/pb_hooks/shared/day_kind_lib.js"), "utf8")
    assert.deepEqual(comparesADayKind(text), [])
    assert.deepEqual([...dayKinds.dayKinds()].sort(), [...pack.day_kinds].sort())
  })
})
