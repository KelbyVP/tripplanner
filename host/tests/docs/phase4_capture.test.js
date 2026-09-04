/**
 * `docs/tdd-01-architecture.md` §8 Phase 4 is the capture plan. This holds it to
 * the tree.
 *
 * WHY THIS EXISTS
 * ---------------
 * On 2026-09-03 every one of the seven Phase 4 rows read as future work:
 *
 *   | 4.1 | Audio via `IMediaCapture` |
 *   | 4.2 | Photo, `screen_state = unscreened` |
 *   | 4.3 | Video as a table row, no new class (D16) |
 *   | 4.4 | `speech`. Recording is the memory (D17) |
 *   | 4.5 | Return-to-ship alert; missing offset blocks |
 *   | 4.6 | Radio off, four fixture days |
 *   | 4.7 | Serializer allow-list; no `screens[]` on the wire |
 *
 * Five of the seven were already in the tree. Brief 15 PRs 1-10 and the
 * 36b0bb76 review-fix stack shipped 4.1-4.4 in `client/capture/` and
 * `client/speech/`; Brief 13 shipped 4.5 in `client/LeaveByNotifier.cpp` under
 * a different name. The section preamble also still said Phase 4 depends on
 * libraries 5.4 and 5.5, which Brief 15 shipped ahead of, using the interim
 * seams it wrote instead.
 *
 * Same root cause as host/tests/docs/state_truth.test.js: a fact about the tree
 * was written into prose and nothing ever re-read the tree. A plan that claims
 * as future what is already built sends the next agent to build it twice.
 *
 * So the rule is not "mark the rows Done". It is:
 *
 *   - a row marked Done cites at least one path, and every path it cites is on
 *     disk, so Done cannot be asserted about nothing;
 *   - a row not marked Done is named in OPEN below with the reason it is still
 *     open, and OPEN's ids equal the not-Done ids exactly, in both directions,
 *     so neither list can rot past the other;
 *   - each OPEN row proves it is genuinely open - either a probe that fails the
 *     moment the thing appears in the tree, or a step id, itself checked as
 *     not-Done, that must land first;
 *   - a count a Done row states about a phrase it quotes matches the number of
 *     times the files it cites spell that phrase as a string literal;
 *   - the S15 gap row and the section preamble state nothing the tree already
 *     contradicts.
 *
 * The count rule was added on 2026-09-04, after the first pass of this guard
 * passed a row that miscounted. 4.5 read "the four "Start back" alarms" while
 * Brief 13 K26 locks four bodies of which three say "Start back" and the fourth
 * says "Behind.". Citing a path that exists proved the row was about something
 * real; nothing checked the sentence beside the path.
 *
 * Read-only. It parses the document and stats paths; no network, no git.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readdirSync, readFileSync, statSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const TDD = "docs/tdd-01-architecture.md"
const text = readFileSync(join(root, TDD), "utf8")

/**
 * The rows still open, each with the reason, and each with something that
 * proves it. `absent` fails the moment the tree gains what the row promises.
 * `blockedBy` names a step this same document must still carry as not-Done, and
 * the row's own cell must name it too, so the doc and this table cannot drift.
 */
const OPEN = {
  "4.6": {
    why:
      "the radio-off half is enforced (tools/verify-ui.ps1's no-network sweep covers " +
      "client/capture), but the fixture half is not: client/fixtures/ holds one day, " +
      "escape_day6.json, and the step asks for four",
    absentWhy: "a fourth fixture day means the row is done, not open",
    absent: () =>
      readdirSync(join(root, "client", "fixtures")).filter((f) => f.endsWith(".json"))
        .length < 4,
  },
  "4.7": {
    why:
      "nothing serializes a CaptureRecord outward yet - Brief 15 K13 keeps every row " +
      "backup = local_only - so the allow-list has nothing to guard. The inbound half " +
      "already holds: FileCaptureIndex::ingestRemote drops screen and screen_state",
    blockedBy: "3.6",
  },
}

/** Rows of the `| Step | Then |` table inside the named `###` section. */
function stepRows(heading) {
  const start = text.indexOf(heading)
  assert.notEqual(start, -1, `no section headed ${heading}`)
  const rest = text.slice(start + heading.length)
  const end = rest.indexOf("\n### ")
  const body = end === -1 ? rest : rest.slice(0, end)
  const rows = new Map()
  for (const line of body.split(/\r?\n/)) {
    const cells = line.split("|").map((c) => c.trim())
    if (cells.length < 4 || !line.trimStart().startsWith("|")) continue
    const id = cells[1].replace(/\*/g, "")
    if (!/^\d+(?:\.\d+)?$/.test(id)) continue
    rows.set(id, cells.slice(2, -1).join(" | "))
  }
  return { rows, body }
}

const phase4 = stepRows("### Phase 4 - capture")
const phase3 = stepRows("### Phase 3 - client data layer")

const isDone = (cell) => /^\*\*Done\b/.test(cell)

/**
 * Backticked tokens from a cell that name a repo path: they carry a slash, and
 * they end in a file extension or a directory slash. `MediaKind::Video` and
 * `screen_state` carry no slash and are left alone.
 */
function citedPaths(cell) {
  const out = []
  for (const m of cell.matchAll(/`([^`]+)`/g)) {
    const token = m[1]
    if (!token.includes("/")) continue
    if (!/^[A-Za-z0-9_.\-/]+$/.test(token)) continue
    if (!/(\.[A-Za-z0-9]+|\/)$/.test(token)) continue
    out.push(token)
  }
  return out
}

/** The prose between the section heading and its table. */
function preamble(body) {
  const at = body.indexOf("| Step |")
  return at === -1 ? body : body.slice(0, at)
}

/** Number words a row may count with. Beyond ten a row would name the thing. */
const NUMBER_WORDS = {
  one: 1,
  two: 2,
  three: 3,
  four: 4,
  five: 5,
  six: 6,
  seven: 7,
  eight: 8,
  nine: 9,
  ten: 10,
}

/**
 * Source with `//` and block comments removed. A phrase quoted in a comment is
 * not a string the code spells, and `LeaveByNotifier.cpp` quotes three of its
 * own alarm bodies in comments - counting raw text there answers 4 for a phrase
 * the code spells 3 times, which is a guard that lies.
 */
function stripComments(src) {
  return src.replace(/\/\*[\s\S]*?\*\//g, " ").replace(/\/\/[^\n]*/g, " ")
}

/** Occurrences of `phrase` inside double-quoted literals of `src`. */
function literalOccurrences(src, phrase) {
  let n = 0
  for (const m of stripComments(src).matchAll(/"((?:[^"\\\n]|\\.)*)"/g))
    n += m[1].split(phrase).length - 1
  return n
}

/**
 * Contents of every distinct cited path that is a file on disk. Distinct
 * matters: a cell that names one file twice would otherwise count that file's
 * literals twice, so a row could state any multiple of the truth and pass.
 */
function citedSources(cell) {
  const out = []
  for (const p of new Set(citedPaths(cell))) {
    const abs = join(root, p)
    if (!existsSync(abs) || !statSync(abs).isFile()) continue
    out.push(readFileSync(abs, "utf8"))
  }
  return out
}

describe("TDD Phase 4 states nothing about capture the tree contradicts", () => {
  it("parses the Phase 4 table (expected)", () => {
    assert.deepEqual(
      [...phase4.rows.keys()],
      ["4.1", "4.2", "4.3", "4.4", "4.5", "4.6", "4.7"],
      "Phase 4 must carry steps 4.1 through 4.7 in order"
    )
  })

  it("every path a Done row cites exists (error)", () => {
    const bad = []
    for (const [id, cell] of phase4.rows) {
      if (!isDone(cell)) continue
      const paths = citedPaths(cell)
      if (paths.length === 0) {
        bad.push(`${id} is marked Done and cites no path`)
        continue
      }
      for (const p of paths) {
        if (!existsSync(join(root, p))) bad.push(`${id} cites ${p}, which is not on disk`)
      }
    }
    assert.deepEqual(bad, [], bad.join("\n"))
  })

  /**
   * A Done row may say what a cited file spells and how many of them it
   * spells. `4.5` said `client/LeaveByNotifier.cpp` raises "the four "Start
   * back" alarms"; Brief 13 K26 locks four bodies, of which three say "Start
   * back" and the fourth says "Behind.". Citing an existing path is not enough
   * when the sentence beside it counts wrong.
   *
   * A count that cannot be checked fails too, rather than being skipped: a row
   * citing only a directory, or citing nothing readable, would otherwise state
   * any number and be waved through - the same silent-skip shape this rule was
   * written to close. Occurrences are counted over distinct cited files.
   *
   * Known limit, stated rather than hidden: literalOccurrences strips comments
   * before it reads literals, so a `//` inside a string literal would truncate
   * the rest of that line. No file any Phase 4 row cites contains one (checked
   * 2026-09-04), and the client no-network sweep keeps `://` out of them.
   */
  it("a count a Done row states about a quoted phrase matches the tree (error)", () => {
    const bad = []
    for (const [id, cell] of phase4.rows) {
      if (!isDone(cell)) continue
      const sources = citedSources(cell)
      for (const m of cell.matchAll(
        new RegExp(`\\b(${Object.keys(NUMBER_WORDS).join("|")})\\b\\s+"([^"]+)"`, "g")
      )) {
        const want = NUMBER_WORDS[m[1]]
        const phrase = m[2]
        if (sources.length === 0) {
          bad.push(
            `${id} says ${m[1]} "${phrase}" and cites no file on disk that could ` +
              `carry it, so the count answers to nothing - cite the file that spells it`
          )
          continue
        }
        const got = sources.reduce((n, s) => n + literalOccurrences(s, phrase), 0)
        if (got !== want)
          bad.push(
            `${id} says ${m[1]} "${phrase}", but the files it cites spell that phrase ` +
              `${got} time(s)`
          )
      }
    }
    assert.deepEqual(bad, [], bad.join("\n"))
  })

  it("OPEN names exactly the rows not marked Done (error)", () => {
    const notDone = [...phase4.rows].filter(([, cell]) => !isDone(cell)).map(([id]) => id)
    assert.deepEqual(
      notDone.sort(),
      Object.keys(OPEN).sort(),
      "a row marked Done must leave OPEN, and a row that goes back to open must join it"
    )
  })

  it("each open row proves it is still open (boundary)", () => {
    for (const [id, entry] of Object.entries(OPEN)) {
      assert.ok(entry.why && entry.why.length > 20, `${id} needs a reason in OPEN`)
      if (entry.absent) assert.ok(entry.absent(), `${id}: ${entry.absentWhy}`)
      if (entry.blockedBy) {
        const blocker = phase3.rows.get(entry.blockedBy)
        assert.ok(blocker, `${id} names blocker ${entry.blockedBy}, which no step table carries`)
        assert.ok(
          !isDone(blocker),
          `${id} is held open by ${entry.blockedBy}, which is now Done; re-read ${id}`
        )
        assert.ok(
          phase4.rows.get(id).includes(entry.blockedBy),
          `the ${id} row must name ${entry.blockedBy} as what it waits on`
        )
      }
      assert.ok(
        entry.absent || entry.blockedBy,
        `${id} must carry a probe or a blocking step, not a bare assertion`
      )
    }
  })

  it("the section preamble claims no dependency the tree already went past (error)", () => {
    const pre = preamble(phase4.body)
    const interim = [
      ["5.4", "client/capture/CaptureSources.h"],
      ["5.5", "client/speech/SpeechController.cpp"],
    ]
    for (const [step, seam] of interim) {
      if (!existsSync(join(root, seam))) continue
      // A clause ends at `;`, `)`, `|` or the line, never at a `.`: every step
      // id carries a dot, so `[^.]*` stopped at the first one and let
      // "Depends on 3.5 and 5.4" through the guard written to forbid it.
      assert.ok(
        !new RegExp(`[Dd]epends on[^;)|\\n]*\\b${step.replace(".", "\\.")}\\b`).test(pre),
        `Phase 4 cannot depend on ${step}: it shipped ahead of it on the interim seam ${seam}`
      )
      assert.ok(pre.includes(seam), `the preamble must name the interim seam ${seam}`)
    }
  })

  /**
   * The preamble check above reads one paragraph. The claim it forbids was
   * written twice: the Phase 4 preamble said "Depends on 5.4 and 5.5" and the
   * order-of-work list said "5.4 and 5.5 gate Phase 4" two hundred lines
   * earlier. A guard scoped to one section leaves the other copy standing, so
   * this one sweeps the whole document. A clause ends at `;`, `)` or `|`, so
   * "5.1 and 5.3 gate 3.5/3.6" in the same parenthesis is not read as a claim
   * about Phase 4.
   */
  it("no line anywhere claims 5.4 or 5.5 gates Phase 4 (error)", () => {
    const interim = [
      ["5.4", "client/capture/CaptureSources.h"],
      ["5.5", "client/speech/SpeechController.cpp"],
    ]
    const bad = []
    const lines = text.split(/\r?\n/)
    for (const [step, seam] of interim) {
      if (!existsSync(join(root, seam))) continue
      const id = step.replace(".", "\\.")
      const forward = new RegExp(`\\b${id}\\b[^;)|]*\\bgates?\\b[^;)|]*Phase 4\\b`)
      const backward = new RegExp(
        `Phase 4\\b[^;)|]*\\b(?:depends on|needs|waits on|blocked by)\\b[^;)|]*\\b${id}\\b`
      )
      lines.forEach((line, i) => {
        if (forward.test(line) || backward.test(line))
          bad.push(
            `${TDD}:${i + 1} says ${step} gates Phase 4, which shipped ahead of it on ${seam}: ` +
              line.trim()
          )
      })
    }
    assert.deepEqual(bad, [], bad.join("\n"))
  })

  /**
   * The wave table is the other place the plan states Phase 4's state. Its
   * Status cell was blank while five of the seven rows were already in the
   * tree, which reads as unstarted.
   */
  it("the wave table records every Done Phase 4 step (error)", () => {
    const doneIds = [...phase4.rows].filter(([, cell]) => isDone(cell)).map(([id]) => id)
    if (doneIds.length === 0) return
    const header = text.indexOf("| Wave | Runs | Status |")
    assert.notEqual(header, -1, "no | Wave | Runs | Status | table")
    const rest = text.slice(header)
    const table = rest.slice(0, rest.indexOf("\n\n"))
    const row = table.split(/\r?\n/).find((line) => {
      const cells = line.split("|").map((c) => c.trim())
      return cells.length >= 5 && /^\d+$/.test(cells[1]) && cells[2].includes("Phase 4")
    })
    assert.ok(row, "the wave table must carry a row that runs Phase 4")
    const status = row.split("|").map((c) => c.trim())[3]
    const missing = doneIds.filter((id) => !status.includes(id))
    assert.deepEqual(
      missing,
      [],
      `Phase 4 steps ${missing.join(", ")} are Done in the section 8 table, so the wave ` +
        `row that runs Phase 4 may not omit them: ${row}`
    )
  })

  it("the S15 gap row records Brief 19 as the owner (error)", () => {
    const row = text.split(/\r?\n/).find((l) => /^\|\s*S15\s*\|/.test(l))
    assert.ok(row, "no S15 row in the gap table")
    if (!existsSync(join(root, "client/screening/ScreeningService.cpp"))) return
    assert.ok(
      /Brief 19/.test(row),
      "client/screening/ exists, so S15 must name Brief 19 as its owner: " + row
    )
    assert.ok(
      !/no screening|unowned/i.test(row),
      "S15 may not still read as unowned or as having no screening: " + row
    )
  })
})
