/**
 * Offline Escape caption batch with an injected writer (Brief 09).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generateEscapeCaptions } from "../../tools/generate-escape-captions.mjs"

const JOURNAL_LINES = [
  "We left the pier late.",
  "The swell found us.",
  "We walked until dusk.",
  "The lights hummed softly.",
  "We stayed below decks.",
  "The night went long.",
  "We read in the lounge.",
  "The hours drifted by.",
  "We watched a pale dusk.",
  "We found a quiet quay.",
  "The deck went quiet.",
  "We bought warm bread.",
  "The terrace felt warm.",
  "We sat in the shade.",
  "The market woke early.",
  "We took the long walk.",
  "We packed the last bag.",
]

describe("generateEscapeCaptions", () => {
  it("scripted journal lines pass review (expected)", async () => {
    let i = 0
    const result = await generateEscapeCaptions({
      write: false,
      todayUtc: "2026-08-14",
      generateDay: async (day) => {
        const text = JOURNAL_LINES[i++]
        return { ok: true, date: day.date, text, attempt: 1 }
      },
    })
    assert.equal(result.ok, true, result.error)
    assert.equal(result.rows.length, 17)
    assert.equal(result.rows[2].text, "We walked until dusk.")
    assert.equal(result.plan.entries["2026-09-28"].text, "We walked until dusk.")
  })

  it("a dump writer fails the batch (error)", async () => {
    const result = await generateEscapeCaptions({
      write: false,
      generateDay: async (day) => ({
        ok: false,
        date: day.date,
        reasons: ["words"],
        raw: "too long for the polaroid foot surely",
      }),
    })
    assert.equal(result.ok, false)
    assert.match(String(result.error), /words/)
    assert.equal(result.rows.length, 0)
  })

  it("review rejects a landmark from another port (error)", async () => {
    const lines = JOURNAL_LINES.slice()
    lines[12] = "Golden hour on the rock."
    let i = 0
    const result = await generateEscapeCaptions({
      write: false,
      generateDay: async (day) => {
        const text = lines[i++]
        return { ok: true, date: day.date, text, attempt: 1 }
      },
    })
    assert.equal(result.ok, false)
    assert.match(String(result.error), /wrong place/)
  })
})
