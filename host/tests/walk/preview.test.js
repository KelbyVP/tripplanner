/**
 * Seam: walk_lib.leaveByPreview, pinned against the C++ engine's own triples.
 *
 * The review CLI's table prints the derived leave-by time, which is the reason
 * the review step beats reading a git diff: a reviewer sees "so you leave the
 * Born at 16:50", not two bare numbers. That arithmetic already exists in C++
 * (features/leave-by/LeaveByEngine.cpp) and now also in JS.
 *
 * NO GATE CROSSES THAT LANGUAGE BOUNDARY. host/tests/tools/twin_parity.test.js reads
 * .mjs exports, jscpd's scope is host/pb_hooks and host/tools, and the Brief 12 K22
 * clock-body guard (features/leave-by/tests/tst_leave_by_engine.cpp:694-709) reads only
 * LeaveByEngine.cpp. So this file pins VALUES, not code: it asserts the same
 * triples the C++ test asserts, with the C++ file:line beside each one. A
 * change to LeaveByEngine.cpp still has to be mirrored by hand - what this
 * buys is that the mirror breaks loudly when it is not.
 *
 * leaveByPreview is one subtraction and nothing else: no twelve-hour wrap, no
 * AM/PM, no zero pad, no ':' assembly. It is not a second clock body in the K22
 * sense, and the guard above would say so if it were.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const walk = require(join(root, "host/pb_hooks/assets/walk_lib.js"))

/** tst_leave_by_engine.cpp:40-53, the halifax() fixture, field for field. */
const HALIFAX = {
  allAboardMin: 990,
  walkMin: 18,
  taxiMin: 8,
  contingencyWalk: 0,
  contingencyTaxi: 5,
  bufferMin: 15,
}

describe("leaveByPreview answers the same minutes the C++ engine does", () => {
  it("the Halifax triple: 990 - (18 + 0 + 15) = 957 (expected)", () => {
    // tst_leave_by_engine.cpp:40-53 plus theSlackIsLiveOnTheShipsOwnDay, which
    // reads 957 - 887 = 70 minutes of slack off exactly these inputs.
    assert.equal(walk.leaveByPreview(HALIFAX), 957)
  })

  it("the taxi leg takes its own contingency: 990 - (8 + 5 + 15) = 962 (edge)", () => {
    // LeaveByEngine.cpp's R0: one mode decision, read by the travel sum.
    assert.equal(walk.leaveByPreview({ ...HALIFAX, mode: "taxi" }), 962)
    assert.equal(walk.leaveByPreview({ ...HALIFAX, mode: "walk" }), 957)
  })

  it("both ends of the ship day survive the subtraction (boundary)", () => {
    // tst_leave_by_engine.cpp:292 and :301 - allAboard 0 and allAboard 1439,
    // each with a zero walk and a zero buffer.
    const zeroed = { ...HALIFAX, walkMin: 0, bufferMin: 0 }
    assert.equal(walk.leaveByPreview({ ...zeroed, allAboardMin: 0 }), 0)
    assert.equal(walk.leaveByPreview({ ...zeroed, allAboardMin: 1439 }), 1439)
  })

  it("travel beyond the all-aboard has no leave-by (error)", () => {
    // tst_leave_by_engine.cpp:274-284: a curated walk longer than the shore day
    // is a pack error, and painting nothing is the honest answer.
    assert.equal(walk.leaveByPreview({ ...HALIFAX, allAboardMin: 30, walkMin: 100 }), null)
  })

  it("an absent or impossible all-aboard has no leave-by (error)", () => {
    assert.equal(walk.leaveByPreview({ ...HALIFAX, allAboardMin: null }), null)
    assert.equal(walk.leaveByPreview({ ...HALIFAX, allAboardMin: undefined }), null)
    assert.equal(walk.leaveByPreview({ ...HALIFAX, allAboardMin: "990" }), null)
    assert.equal(walk.leaveByPreview({ ...HALIFAX, allAboardMin: 16.5 }), null)
    assert.equal(walk.leaveByPreview({ ...HALIFAX, allAboardMin: -1 }), null)
    assert.equal(walk.leaveByPreview({ ...HALIFAX, allAboardMin: 1440 }), null)
    assert.equal(walk.leaveByPreview(null), null)
    assert.equal(walk.leaveByPreview(undefined), null)
  })

  it("a missing leg counts as zero minutes, never as a skipped subtraction (boundary)", () => {
    assert.equal(walk.leaveByPreview({ allAboardMin: 990, walkMin: 18 }), 972)
    assert.equal(walk.leaveByPreview({ allAboardMin: 990 }), 990)
    // A non-numeric leg is not silently coerced into a shorter walk.
    assert.equal(walk.leaveByPreview({ allAboardMin: 990, walkMin: "18" }), null)
    assert.equal(walk.leaveByPreview({ allAboardMin: 990, bufferMin: 2.5 }), null)
  })

  it("is one subtraction, with no clock formatting anywhere in the file (expected)", () => {
    // The Brief 12 K22 shape sweep, applied to the JS side by hand because no
    // gate crosses the language boundary.
    const source = readFileSync(join(root, "host/pb_hooks/assets/walk_lib.js"), "utf8")
      // Both comment forms, so a doc comment that NAMES a banned shape - this
      // file's own "no AM/PM" note - does not read as the shape.
      .replace(/\/\*[\s\S]*?\*\//g, "")
      .split("\n")
      .map((line) => {
        const at = line.indexOf("//")
        return at < 0 ? line : line.slice(0, at)
      })
      .join("\n")
    for (const shape of ["padStart", "toLocaleTimeString", "AM", "PM", "% 12", "%12"]) {
      assert.equal(
        source.includes(shape),
        false,
        "walk_lib.js has grown a clock body: " + shape
      )
    }
  })
})
