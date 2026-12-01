/**
 * Pure ashore-window tests - Brief 12 PR 1.
 *
 * Seam 1: ashore_lib -> timeline_lib.parseShipTime (K4, one parse, no copied regex).
 * Seam 2: no export without a reader (the C46 shape), which is why hasWindow
 *         is gone - K19 leaves it no possible caller.
 * Seam 3: validateDayAshore(values) -> error list (K19 shape only, never a pair).
 *
 * No live PocketBase. Modelled on tests/timeline/timeline.test.js.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { readdirSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const ashore = require(join(root, "host/pb_hooks/shared/ashore_lib.js"))
const timeline = require(join(root, "host/pb_hooks/shared/timeline_lib.js"))

/**
 * An export that nothing reads is the C46 shape: authored, gated by its own
 * tests, and running nowhere. `pickRequested` and `runQueue` both survived
 * their own fix that way. An entry here says an export is deliberately not
 * called, and why - anything else must have a reader.
 */
const EXPORTED_FOR_STRUCTURE = {
  parseShipTime:
    "K4. The identity re-export is the assertion: `ashore.parseShipTime === " +
    "timeline.parseShipTime` is only satisfiable without a second regex here. " +
    "Production reaches the parse through validateDayAshore, which calls " +
    "timeline_lib directly.",
}

/** Every .js/.mjs under host/pb_hooks and tools, recursively. */
function sourceFiles(dir) {
  const out = []
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const full = join(dir, entry.name)
    if (entry.isDirectory()) out.push(...sourceFiles(full))
    else if (/\.(js|mjs)$/.test(entry.name)) out.push(full)
  }
  return out
}

/** A full valid Escape port day (K13 seed defaults). */
function portDay(overrides) {
  return Object.assign(
    {
      arrival: "08:00",
      gangway_open: "08:00",
      all_aboard: "16:30",
      tender: false,
      tender_out_min: 0,
      tender_back_min: 0,
      gangway_queue_min: 0,
    },
    overrides || {},
  )
}

describe("ashore_lib module shape", () => {
  it("re-exports timeline_lib.parseShipTime as the same function object (K4)", () => {
    assert.equal(ashore.parseShipTime, timeline.parseShipTime)
  })

  it("exports the two field tables in migration field order", () => {
    assert.deepEqual(ashore.ASHORE_TIME_FIELDS, [
      "arrival",
      "gangway_open",
      "all_aboard",
    ])
    assert.deepEqual(ashore.ASHORE_MINUTE_FIELDS, [
      "tender_out_min",
      "tender_back_min",
      "gangway_queue_min",
    ])
  })

  it("exports nothing that no production file reads (the C46 shape)", () => {
    const requirers = sourceFiles(join(root, "host/pb_hooks"))
      .concat(sourceFiles(join(root, "host/tools")))
      .filter((f) => !f.endsWith("shared/ashore_lib.js"))
      .map((f) => ({ file: f, text: readFileSync(f, "utf8") }))
      .filter((f) => f.text.includes("shared/ashore_lib.js"))
    assert.ok(requirers.length > 0, "nothing requires ashore_lib.js at all")

    const unread = Object.keys(ashore).filter(
      (name) =>
        !EXPORTED_FOR_STRUCTURE[name] &&
        !requirers.some((f) => f.text.includes("." + name)),
    )
    assert.deepEqual(
      unread,
      [],
      "exported and never read; delete it or cite it in EXPORTED_FOR_STRUCTURE",
    )
  })
})

describe("ashore_lib.parseShipTime", () => {
  it("parses zero-padded HH:MM to ship-local minutes", () => {
    assert.equal(ashore.parseShipTime("08:00"), 480)
    assert.equal(ashore.parseShipTime("16:30"), 990)
  })

  it("parses both day boundaries", () => {
    assert.equal(ashore.parseShipTime("00:00"), 0)
    assert.equal(ashore.parseShipTime("23:59"), 1439)
  })

  it("returns null for empty, null and undefined", () => {
    assert.equal(ashore.parseShipTime(""), null)
    assert.equal(ashore.parseShipTime(null), null)
    assert.equal(ashore.parseShipTime(undefined), null)
  })

  it("returns null for unpadded, out-of-range and malformed strings", () => {
    assert.equal(ashore.parseShipTime("8:00"), null)
    assert.equal(ashore.parseShipTime("24:00"), null)
    assert.equal(ashore.parseShipTime("08:60"), null)
    assert.equal(ashore.parseShipTime("aa:bb"), null)
    assert.equal(ashore.parseShipTime("08:00:00"), null)
  })
})

describe("ashore_lib.normalizeDayAshore", () => {
  it("returns nothing to change for an already-canonical port day", () => {
    assert.deepEqual(ashore.normalizeDayAshore(portDay()), {})
  })

  it("names the clock columns that are stored with surrounding whitespace", () => {
    // The defect this closes: parseShipTime trims, so " 16:30" VALIDATES, and
    // 013 puts no pattern on the column, so " 16:30" is what the wire returns.
    // The client then has two readers of one legal value - the diary trims and
    // paints the red row, TimeDomain::parseShipHhmm does not and drops the
    // leave-by chip - so one day warns about a deadline it will not show.
    assert.deepEqual(ashore.normalizeDayAshore(portDay({ all_aboard: " 16:30" })), {
      all_aboard: "16:30",
    })
    assert.deepEqual(
      ashore.normalizeDayAshore(
        portDay({ arrival: "08:00\t", gangway_open: "\n08:00 " }),
      ),
      { arrival: "08:00", gangway_open: "08:00" },
    )
  })

  it("leaves a malformed clock alone, so validateDayAshore still names it", () => {
    // Trimming is not rescuing. "8:00" stays "8:00" and stays a 400.
    assert.deepEqual(ashore.normalizeDayAshore(portDay({ arrival: " 8:00 " })), {
      arrival: "8:00",
    })
    assert.deepEqual(ashore.validateDayAshore({ arrival: "8:00" }), [
      "days.arrival must be HH:MM",
    ])
  })

  it("never names a blank, a missing key or a non-string", () => {
    // A blank column is a day nobody goes ashore on, and rewriting "" to "" is
    // a write with no reason. Absent stays absent.
    assert.deepEqual(ashore.normalizeDayAshore({ all_aboard: "" }), {})
    assert.deepEqual(ashore.normalizeDayAshore({ all_aboard: "   " }), {})
    assert.deepEqual(ashore.normalizeDayAshore({ all_aboard: null }), {})
    assert.deepEqual(ashore.normalizeDayAshore({}), {})
    assert.deepEqual(ashore.normalizeDayAshore(undefined), {})
    assert.deepEqual(ashore.normalizeDayAshore(null), {})
    assert.deepEqual(ashore.normalizeDayAshore("nonsense"), {})
  })

  it("touches only the three clock columns, never the durations or tender", () => {
    assert.deepEqual(
      ashore.normalizeDayAshore(
        portDay({ tender: false, tender_out_min: 0, gangway_queue_min: 5 }),
      ),
      {},
    )
  })
})

describe("ashore_lib has no pair rule (K19)", () => {
  it("exposes no hasWindow, because no server path may require a pair", () => {
    // The K5/K18 bound cases moved to validateDayAshore below, which is where
    // the server's only rule about these columns lives: shape, never pairing.
    // A window is the client's question; the server keeps a half-filled port
    // day legal, so a hasWindow here could have no caller by construction.
    assert.equal(ashore.hasWindow, undefined)
    assert.deepEqual(ashore.validateDayAshore({ gangway_open: "22:00" }), [])
    assert.deepEqual(ashore.validateDayAshore({ all_aboard: "01:00" }), [])
  })
})

describe("ashore_lib.validateDayAshore", () => {
  it("accepts a full valid port day", () => {
    assert.deepEqual(ashore.validateDayAshore(portDay()), [])
  })

  it("accepts a sea day of empty strings, false and zeros", () => {
    assert.deepEqual(
      ashore.validateDayAshore({
        arrival: "",
        gangway_open: "",
        all_aboard: "",
        tender: false,
        tender_out_min: 0,
        tender_back_min: 0,
        gangway_queue_min: 0,
      }),
      [],
    )
  })

  it("accepts an object with no ashore keys at all", () => {
    assert.deepEqual(ashore.validateDayAshore({}), [])
  })

  it("accepts a missing or non-object values bag", () => {
    assert.deepEqual(ashore.validateDayAshore(undefined), [])
    assert.deepEqual(ashore.validateDayAshore(null), [])
    assert.deepEqual(ashore.validateDayAshore("nonsense"), [])
  })

  it("accepts null on every field", () => {
    assert.deepEqual(
      ashore.validateDayAshore({
        arrival: null,
        gangway_open: null,
        all_aboard: null,
        tender: null,
        tender_out_min: null,
        tender_back_min: null,
        gangway_queue_min: null,
      }),
      [],
    )
  })

  it("accepts one bound only (K19 does not require a pair)", () => {
    assert.deepEqual(
      ashore.validateDayAshore({ gangway_open: "08:00", all_aboard: "" }),
      [],
    )
    assert.deepEqual(
      ashore.validateDayAshore({ gangway_open: "", all_aboard: "16:30" }),
      [],
    )
  })

  it("accepts a K18 wrap pair", () => {
    assert.deepEqual(
      ashore.validateDayAshore(
        portDay({ gangway_open: "22:00", all_aboard: "01:00" }),
      ),
      [],
    )
  })

  it("rejects an unpadded arrival", () => {
    assert.deepEqual(ashore.validateDayAshore(portDay({ arrival: "8:00" })), [
      "days.arrival must be HH:MM",
    ])
  })

  it("rejects all_aboard 24:00", () => {
    assert.deepEqual(
      ashore.validateDayAshore(portDay({ all_aboard: "24:00" })),
      ["days.all_aboard must be HH:MM"],
    )
  })

  it("rejects gangway_open 08:60", () => {
    assert.deepEqual(
      ashore.validateDayAshore(portDay({ gangway_open: "08:60" })),
      ["days.gangway_open must be HH:MM"],
    )
  })

  it("rejects a negative tender_back_min", () => {
    assert.deepEqual(
      ashore.validateDayAshore(portDay({ tender_back_min: -1 })),
      ["days.tender_back_min must be a number >= 0"],
    )
  })

  it("rejects a non-numeric gangway_queue_min", () => {
    assert.deepEqual(
      ashore.validateDayAshore(portDay({ gangway_queue_min: "abc" })),
      ["days.gangway_queue_min must be a number >= 0"],
    )
  })

  it("rejects a boolean tender_out_min", () => {
    assert.deepEqual(
      ashore.validateDayAshore(portDay({ tender_out_min: true })),
      ["days.tender_out_min must be a number >= 0"],
    )
  })

  it("accepts tender_out_min 0", () => {
    assert.deepEqual(ashore.validateDayAshore(portDay({ tender_out_min: 0 })), [])
  })

  it("accepts tender_out_min 1440 (a duration has no upper bound)", () => {
    assert.deepEqual(
      ashore.validateDayAshore(portDay({ tender_out_min: 1440 })),
      [],
    )
  })

  it("rejects a non-boolean tender", () => {
    assert.deepEqual(ashore.validateDayAshore(portDay({ tender: "yes" })), [
      "days.tender must be a boolean",
    ])
  })

  it("accepts tender true and tender false", () => {
    assert.deepEqual(ashore.validateDayAshore(portDay({ tender: true })), [])
    assert.deepEqual(ashore.validateDayAshore(portDay({ tender: false })), [])
  })

  it("reports two malformed fields in field-table order", () => {
    const errors = ashore.validateDayAshore(
      portDay({ all_aboard: "4:30", arrival: "8:00" }),
    )
    assert.equal(errors.length, 2)
    assert.deepEqual(errors, [
      "days.arrival must be HH:MM",
      "days.all_aboard must be HH:MM",
    ])
  })

  it("reports every malformed field in field-table order", () => {
    const errors = ashore.validateDayAshore({
      gangway_queue_min: true,
      tender_back_min: "abc",
      tender_out_min: -1,
      tender: "yes",
      all_aboard: "24:00",
      gangway_open: "08:60",
      arrival: "8:00",
    })
    assert.deepEqual(errors, [
      "days.arrival must be HH:MM",
      "days.gangway_open must be HH:MM",
      "days.all_aboard must be HH:MM",
      "days.tender must be a boolean",
      "days.tender_out_min must be a number >= 0",
      "days.tender_back_min must be a number >= 0",
      "days.gangway_queue_min must be a number >= 0",
    ])
  })
})

describe("decideDayBody - the C13 server half (step 1.16)", () => {
  it("accepts a create that names the offset, zero included (expected)", () => {
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: -180 }, "create"), [])
    // Zero is the case a required column could never accept, and it is a legal
    // UTC day. That is why the guard is here and not on the column.
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: 0 }, "create"), [])
  })

  it("refuses a create that leaves the offset unsaid, and says why (error)", () => {
    const errors = ashore.decideDayBody({ date: "2026-09-26" }, "create")
    assert.equal(errors.length, 1)
    assert.match(errors[0], /must be named on create \(C13\)/)
    assert.match(errors[0], /cannot distinguish an absent offset from offset 0/)
    assert.deepEqual(ashore.decideDayBody(null, "create").length, 1)
  })

  it("lets a PATCH of one other field alone (expected)", () => {
    assert.deepEqual(ashore.decideDayBody({ place_name: "Halifax" }, "update"), [])
    assert.deepEqual(ashore.decideDayBody({}, "update"), [])
    assert.deepEqual(ashore.decideDayBody({}, undefined), [])
  })

  it("refuses a value that is not a whole number of minutes (error)", () => {
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: null }, "create"), [
      "days.segment_time_offset_min must be a number of minutes, not null",
    ])
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: "" }, "create"), [
      'days.segment_time_offset_min must be a number of minutes, not ""',
    ])
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: true }, "create"), [
      "days.segment_time_offset_min must be a number of minutes, not true",
    ])
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: "abc" }, "create"), [
      "days.segment_time_offset_min must be a whole number of minutes",
    ])
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: 30.5 }, "create"), [
      "days.segment_time_offset_min must be a whole number of minutes",
    ])
  })

  it("holds the offset inside the range a real zone can reach (boundary)", () => {
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: -720 }, "create"), [])
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: 840 }, "create"), [])
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: -721 }, "create"), [
      "days.segment_time_offset_min -721 is outside -720..840",
    ])
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: 841 }, "create"), [
      "days.segment_time_offset_min 841 is outside -720..840",
    ])
  })

  it("takes a string that is a number, as a form would send it (edge)", () => {
    assert.deepEqual(ashore.decideDayBody({ segment_time_offset_min: "-180" }, "create"), [])
  })
})
