/**
 * Offline Escape caption batch with an injected writer (Brief 09).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { join } from "node:path"
import { clientAssetWrite, generateEscapeCaptions } from "../../tools/generate-escape-captions.mjs"
import { repoRoot } from "../support/repo-root.js"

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

  it("generateDay retries a rejected line then accepts (expected)", async () => {
    const { generateDay } = await import("../../tools/generate-escape-captions.mjs")
    const { DAY_DEFS } = await import("../../../kit/data/trips/reference-trip-data.js")
    const { readFileSync } = await import("node:fs")
    const { dirname, join } = await import("node:path")
    const { fileURLToPath } = await import("node:url")
    const root = repoRoot()
    const fixture = JSON.parse(
      readFileSync(join(root, "client/fixtures/escape_day6.json"), "utf8")
    )
    const day = DAY_DEFS.find((d) => d.date === "2026-09-28")
    let n = 0
    const out = await generateDay(day, fixture, [], 0, async () => {
      n++
      if (n === 1) return { text: "x" }
      return { text: "We walked until dusk." }
    })
    assert.equal(out.ok, true, (out.reasons || []).join("; "))
    assert.equal(out.text, "We walked until dusk.")
    assert.ok(n >= 2)
  })

  it("generateDay fails after the attempt cap (error)", async () => {
    const { generateDay } = await import("../../tools/generate-escape-captions.mjs")
    const { DAY_DEFS } = await import("../../../kit/data/trips/reference-trip-data.js")
    const { readFileSync } = await import("node:fs")
    const { dirname, join } = await import("node:path")
    const { fileURLToPath } = await import("node:url")
    const root = repoRoot()
    const fixture = JSON.parse(
      readFileSync(join(root, "client/fixtures/escape_day6.json"), "utf8")
    )
    const day = DAY_DEFS.find((d) => d.date === "2026-09-28")
    const out = await generateDay(day, fixture, [], 0, async () => ({ text: "x" }))
    assert.equal(out.ok, false)
    assert.ok((out.reasons || []).length >= 1)
  })

  it("uses the default generateDay wrapper with a writer (expected)", async () => {
    let i = 0
    const result = await generateEscapeCaptions({
      write: false,
      todayUtc: "2026-08-14",
      writer: async () => ({ text: JOURNAL_LINES[i++] || "We packed the last bag." }),
    })
    assert.equal(result.ok, true, result.error)
    assert.equal(result.rows.length, 17)
  })

  it("generateDay reports a fill failure when the subject id is empty (error)", async () => {
    const { generateDay } = await import("../../tools/generate-escape-captions.mjs")
    const out = await generateDay(
      { date: "", kind: "port", place_name: "Halifax", country: "Canada" },
      { days: [] },
      [],
      0,
      async () => ({ text: "We walked until dusk." })
    )
    assert.equal(out.ok, false)
    assert.ok((out.reasons || []).length >= 1)
  })

  it("refuses a write into client/assets (error)", async () => {
    const refused = await generateEscapeCaptions({
      write: true,
      generateDay: async (day) => ({
        ok: true,
        date: day.date,
        text: "We walked until dusk.",
        attempt: 1,
      }),
    })
    assert.equal(refused.ok, false)
    assert.match(refused.error, /client\/assets/)
    const assets = join(repoRoot(), "client", "assets")
    assert.equal(clientAssetWrite(assets).ok, false)
    assert.equal(clientAssetWrite(join(assets, "captions", "x.json")).ok, false)
    assert.equal(clientAssetWrite(join(repoRoot(), "host", "tools", "x.json")).ok, true)
  })

  it("writes a caption manifest to destPath (expected)", async () => {
    const { mkdtempSync } = await import("node:fs")
    const { join } = await import("node:path")
    const { tmpdir } = await import("node:os")
    let i = 0
    const dest = join(mkdtempSync(join(tmpdir(), "tp-cap-")), "captions_manifest.json")
    const result = await generateEscapeCaptions({
      write: true,
      destPath: dest,
      todayUtc: "2026-08-14",
      generateDay: async (day) => {
        const text = JOURNAL_LINES[i++]
        return { ok: true, date: day.date, text, attempt: 1 }
      },
    })
    assert.equal(result.ok, true, result.error)
  })

  it("isMainModule matches only this file (boundary)", async () => {
    const { isMainModule } = await import("../../tools/generate-escape-captions.mjs")
    const { fileURLToPath } = await import("node:url")
    assert.equal(isMainModule([], import.meta.url), false)
    assert.equal(isMainModule(["node", "C:\\\\not-this.mjs"], import.meta.url), false)
    const self = new URL("../../tools/generate-escape-captions.mjs", import.meta.url)
    assert.equal(isMainModule(["node", fileURLToPath(self)], self.href), true)
  })

  it("main prints a dry-run and a failed streak (boundary)", async () => {
    const { main } = await import("../../tools/generate-escape-captions.mjs")
    const okPlan = {
      ok: true,
      rows: [{ subject_key: "days:2026-09-28", text: "We walked until dusk." }],
      plan: { bundle_version: "1" },
    }
    const exits = []
    const origExit = process.exit
    process.exit = (code) => {
      exits.push(code)
      throw new Error("exit " + code)
    }
    try {
      await main(["node", "generate-escape-captions.mjs"], async () => okPlan)
      await main(["node", "generate-escape-captions.mjs", "--streak", "2"], async () => okPlan)
      await assert.rejects(
        () =>
          main(["node", "generate-escape-captions.mjs", "--streak", "2"], async () => ({
            ok: false,
            error: "boom",
          })),
        /exit 1/
      )
      await assert.rejects(
        () => main(["node", "generate-escape-captions.mjs"], async () => ({ ok: false, error: "boom" })),
        /exit 1/
      )
      const { mkdtempSync, existsSync } = await import("node:fs")
      const { tmpdir } = await import("node:os")
      const banned = join(repoRoot(), "client", "assets", "captions", "nope.json")
      await assert.rejects(
        () =>
          main(["node", "generate-escape-captions.mjs", "--streak", "2", "--write"], async () => okPlan, {
            destPath: banned,
          }),
        /exit 1/
      )
      const dest = join(mkdtempSync(join(tmpdir(), "tp-cap-")), "captions_manifest.json")
      await main(
        ["node", "generate-escape-captions.mjs", "--streak", "2", "--write"],
        async () => okPlan,
        { destPath: dest }
      )
      assert.equal(existsSync(dest), true)
    } finally {
      process.exit = origExit
    }
    assert.ok(exits.includes(1))
  })
})
