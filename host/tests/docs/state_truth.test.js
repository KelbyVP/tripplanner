/**
 * `CLAUDE.md` and `docs/HANDOFF.md` are the two files every session reads first.
 * This holds them to what a machine can check.
 *
 * WHY THIS EXISTS
 * ---------------
 * On 2026-09-03 both files were feeding false state into every session.
 *
 *   CLAUDE.md said the branch carried "63 commits master does not" and that
 *   those commits had "no open PR". Measured the same morning:
 *   `git rev-list --count origin/master..HEAD` = 75, and `gh pr list` showed
 *   PR #67 open, brief-14/group-positions -> master, not a draft.
 *
 *   docs/HANDOFF.md - the file CLAUDE.md's own authority table names as the
 *   owner of project state - had a State table that stopped at wave 7 while
 *   CLAUDE.md's ran to 17, still asked for a branch that was fully absorbed to
 *   be split into PRs, and still listed two items as open for Kelby that had
 *   shipped weeks earlier.
 *
 * Both defects have one root cause: a fact that only `git` or `gh` can answer
 * was copied into prose, and nothing ever re-measured it. The same shape as
 * every other rule this repo keeps in prose with nothing structural behind it
 * (see host/tests/tools/test_list.test.js).
 *
 * So the fix is not "write the right number down". It is:
 *
 *   - a measured fact is never stated as a literal; the doc names the command
 *     that answers it, and the reader runs it;
 *   - the wave ledger has exactly one home. Holding two tables in parity would
 *     only police the drift; deleting the second one removes it. The surviving
 *     copy is CLAUDE.md's, because CLAUDE.md is loaded into every session and
 *     is therefore the copy that stays true - which is why it was the accurate
 *     one on 2026-09-03 and docs/HANDOFF.md's was ten waves behind;
 *   - the blocked-on-Kelby list has one home, docs/HANDOFF.md, and CLAUDE.md
 *     points at it instead of carrying a second copy that drifts;
 *   - every docs path either file cites must exist.
 *
 * Read-only. No network, no git invocation - it parses the two files.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readFileSync, readdirSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const CLAUDE = "CLAUDE.md"
const HANDOFF = "docs/HANDOFF.md"

function read(rel) {
  return readFileSync(join(root, rel), "utf8")
}

const claude = read(CLAUDE)
const handoff = read(HANDOFF)

/**
 * Claim shapes that rot the moment anyone commits or touches GitHub. Each is a
 * literal that was wrong in the tree on 2026-09-03, or the same sentence with
 * the number changed. The replacement is always the measuring command below.
 */
const ROTTING_CLAIMS = [
  {
    re: /\d+\s*\*{0,2}\s*commits?\s+(?:that\s+)?master\s+does\s+not/i,
    why: "an ahead-of-master count is `git rev-list --count origin/master..HEAD`, not a literal",
  },
  {
    re: /\bcarries\s+\*{0,2}\d+\s+commits\b/i,
    why: "same count, same command; it changes on every commit",
  },
  {
    re: /\b\d+\s+commits?\s+ahead\b/i,
    why: "same count, same command",
  },
  {
    re: /\bno\s+open\s+(?:PR|pull\s+request)\b/i,
    why: "PR state is `gh pr list`; the tree claimed this while PR #67 was open",
  },
  {
    re: /\bno\s+(?:PR|pull\s+request)\s+opened\b/i,
    why: "same claim, other wording; three wave rows carried it after their PRs had merged",
  },
  {
    re: /\bnot\s+pushed\b/i,
    why: "push state is `git rev-list --count origin/<branch>..HEAD`; a wave row said this about work already on origin",
  },
  {
    re: /\b(?:un-?merged|(?:not|never)\s+(?:yet\s+)?(?:been\s+)?merged)\b/i,
    why: "merge state is `git merge-base --is-ancestor <ref> origin/master`; CLAUDE.md carried this about `recovery/i3-rewire-2026-08-22` on 2026-09-03 while that branch was already an ancestor of origin/master, contradicting docs/HANDOFF.md's own line on the same branch",
  },
]

/** Commands the two files must name, so a reader measures instead of believing. */
const REQUIRED_COMMANDS = [
  "git rev-list --count origin/master..HEAD",
  "gh pr list",
  "git merge-base --is-ancestor",
]

/** Leading cells of the rows under the table whose header names `Wave`. */
function waveIds(text) {
  const lines = text.split(/\r?\n/)
  const ids = []
  let inTable = false
  for (const line of lines) {
    const cells = line.split("|").map((c) => c.trim())
    const isRow = line.trimStart().startsWith("|") && cells.length > 2
    if (!inTable) {
      if (isRow && /^wave$/i.test(cells[1])) inTable = true
      continue
    }
    if (!isRow) {
      inTable = false
      continue
    }
    const id = cells[1]
    if (/^-+$/.test(id) || id === "") continue
    if (/^\d+$/.test(id)) ids.push(Number(id))
  }
  return ids
}

/**
 * Table rows that no markdown renderer will read as part of a table, because a
 * blank line severs them from their header.
 *
 * `waveIds` above walks forward from the `Wave` header and stops at the first
 * line that is not a row - which is what a renderer does. That makes a severed
 * row invisible to the 1..N contiguity assertion as well as to the reader: on
 * 2026-09-04 wave 18 sat one blank line below wave 17, so the ledger parsed as
 * 1..17 and passed while the eighteenth row rendered as an orphan. The same
 * defect had already been fixed once, in Brief 12 PR 8 finding (e).
 *
 * A block of contiguous `|` lines is a table only if its second line is the
 * `|---|---|` delimiter. Every other block is severed, whatever it holds.
 */
function severedTableRows(text) {
  const lines = text.split(/\r?\n/)
  const isRow = (l) => /^\s*\|/.test(l)
  const isDelim = (l) =>
    isRow(l) &&
    l
      .split("|")
      .slice(1, -1)
      .every((c) => /^\s*:?-+:?\s*$/.test(c))
  const severed = []
  let i = 0
  while (i < lines.length) {
    if (!isRow(lines[i])) {
      i += 1
      continue
    }
    let end = i
    while (end + 1 < lines.length && isRow(lines[end + 1])) end += 1
    if (!(end > i && isDelim(lines[i + 1]))) {
      for (let j = i; j <= end; j += 1) severed.push(`${j + 1}: ${lines[j].slice(0, 60)}`)
    }
    i = end + 1
  }
  return severed
}

/**
 * The prose between the `Gate lines` sentence and the `Configure from the repo
 * root` sentence: CLAUDE.md's one home for the tip's gate numbers.
 *
 * Both anchors are asserted, so renaming either fails loudly here instead of
 * silently handing back an empty block that passes every check below.
 */
function tipGateBlock(text) {
  const lines = text.split(/\r?\n/)
  const start = lines.findIndex((l) => /^Gate lines\b/.test(l))
  const end = lines.findIndex((l) => /^Configure from the repo root\b/.test(l))
  return { start, end, lines: start >= 0 && end > start ? lines.slice(start, end) : [] }
}

/** Lines of a block that sit outside its fenced ``` regions, with 1-based numbers. */
function outsideFences(blockLines, offset) {
  const out = []
  let fenced = false
  blockLines.forEach((line, i) => {
    if (/^```/.test(line)) {
      fenced = !fenced
      return
    }
    if (!fenced) out.push({ n: offset + i + 1, line })
  })
  return out
}

/**
 * `| K-3 |` row ids from the blocked-on-Kelby table, INCLUDING closed rows.
 *
 * A struck id (`| ~~**K-7**~~ |`) counts. It did not until 2026-09-06, and that
 * made the contiguity assertion below unable to express the ordinary case of an
 * item closing in the MIDDLE of the list: striking K-7 dropped it out of the id
 * set, so 1..11 became 1..6, 8..11 and the gate failed on a ledger that was
 * correct. It happened to work for K-12 only because K-12 sits last, where a
 * missing id looks like a shorter list rather than a gap.
 *
 * Ids are stable and closure is orthogonal to them. Renumbering on a closure is
 * the alternative and it is worse: every reference to K-n elsewhere in the tree
 * would move, silently, and `docs/HANDOFF.md` is cited by id from CLAUDE.md,
 * the design briefs and the run logs.
 */
function blockedIds(text) {
  return [...text.matchAll(/^\|\s*(?:~~)?\*{0,2}K-(\d+)\*{0,2}(?:~~)?\s*\|/gm)].map((m) =>
    Number(m[1])
  )
}

/**
 * `| **W1** | ... |` rows, as `{ id, closed }`.
 *
 * A design brief owns whether a verification item is closed - its section 15
 * row states the result and the date. `docs/HANDOFF.md` carries a second list
 * of the same items under "Open verification", and nothing held the two in
 * step: on 2026-09-04 `docs/design-brief-15-capture.md:1213` read
 * "**W1** | **CLOSED on 2026-09-03.**" while `docs/HANDOFF.md:227` still listed
 * W1 as work to do. Same root cause as the wave ledger and the blocked list -
 * one fact, two homes, no check.
 *
 * The two homes stay, because they answer different questions (a brief row
 * records the result, the HANDOFF row is the queue), so the fix is parity: the
 * HANDOFF list holds exactly the brief rows that are not closed.
 */
function verificationRows(text) {
  return [...text.matchAll(/^\|\s*\*{0,2}(W\d+)\*{0,2}\s*\|([^|]*)\|/gm)].map((m) => ({
    id: m[1],
    closed: /^\s*\*{0,2}CLOSED\b/i.test(m[2]),
  }))
}

/** Every `docs/design-brief-*.md` on disk, so a new brief joins the check by existing. */
function designBriefPaths() {
  return readdirSync(join(root, "docs"))
    .filter((f) => /^design-brief-.*\.md$/.test(f))
    .map((f) => `docs/${f}`)
}

/**
 * Every `docs/....md` path cited in prose, globs excluded.
 *
 * The lookbehind is load-bearing: `client/docs/look-lock/README.md` is a real
 * file, and matching from the bare `docs/` inside it reports a missing
 * `docs/look-lock/README.md` that nothing ever cited. The optional `client/`
 * keeps that path checked rather than merely skipped.
 */
function citedDocPaths(text) {
  const re = /(?<![A-Za-z0-9._/-])(?:client\/)?docs\/[A-Za-z0-9._/-]*\.md/g
  return [...new Set([...text.matchAll(re)].map((m) => m[0]))].filter((p) => !p.includes("*"))
}

describe("CLAUDE.md and docs/HANDOFF.md state only what can be checked", () => {
  it("reads both files (expected)", () => {
    assert.ok(claude.length > 2000, "CLAUDE.md did not load")
    assert.ok(handoff.length > 2000, "docs/HANDOFF.md did not load")
  })

  it("neither file states a measured fact as a literal (error)", () => {
    const hits = []
    for (const [rel, text] of [
      [CLAUDE, claude],
      [HANDOFF, handoff],
    ]) {
      for (const claim of ROTTING_CLAIMS) {
        const m = claim.re.exec(text)
        if (m) hits.push(`${rel}: "${m[0].trim()}" - ${claim.why}`)
      }
    }
    assert.deepEqual(hits, [], hits.join("\n"))
  })

  it("both files name the commands that answer those facts (expected)", () => {
    for (const [rel, text] of [
      [CLAUDE, claude],
      [HANDOFF, handoff],
    ]) {
      for (const cmd of REQUIRED_COMMANDS) {
        assert.ok(text.includes(cmd), `${rel} must name \`${cmd}\``)
      }
    }
  })

  it("the wave ledger has one home, and it is CLAUDE.md (error)", () => {
    const inClaude = waveIds(claude)
    assert.ok(inClaude.length > 5, "no wave table parsed out of CLAUDE.md")
    assert.deepEqual(
      inClaude,
      inClaude.map((_, i) => i + 1),
      "wave ids must run 1..N with no gap and no duplicate: " + inClaude.join(", ")
    )
    assert.deepEqual(
      waveIds(handoff),
      [],
      "docs/HANDOFF.md carries a second wave table; delete it and point at CLAUDE.md's"
    )
    assert.ok(
      /wave[^\n]*CLAUDE\.md|CLAUDE\.md[^\n]*wave/i.test(handoff),
      "docs/HANDOFF.md must name CLAUDE.md as the home of the wave ledger"
    )
  })

  it("the blocked-on-Kelby list lives in docs/HANDOFF.md alone (error)", () => {
    const ids = blockedIds(handoff)
    assert.ok(ids.length >= 5, "docs/HANDOFF.md carries no K-n blocked table")
    assert.deepEqual(
      ids,
      ids.map((_, i) => i + 1),
      "K-n ids must run 1..N with no gap and no duplicate: " + ids.join(", ")
    )
    assert.deepEqual(
      blockedIds(claude),
      [],
      "CLAUDE.md carries a second copy of the blocked list; point at docs/HANDOFF.md instead"
    )
    assert.ok(
      /blocked[^\n]*docs\/HANDOFF\.md|docs\/HANDOFF\.md[^\n]*blocked/i.test(claude),
      "CLAUDE.md must point at docs/HANDOFF.md as the home of the blocked list"
    )
  })

  it("no table row is severed from its header (error)", () => {
    const hits = []
    for (const [rel, text] of [
      [CLAUDE, claude],
      [HANDOFF, handoff],
    ]) {
      for (const row of severedTableRows(text)) hits.push(`${rel}:${row}`)
    }
    assert.deepEqual(
      hits,
      [],
      "a blank line severs these rows from their table; a renderer and `waveIds` both stop above them:\n" +
        hits.join("\n")
    )
  })

  /**
   * The tip's gate numbers live in exactly one fence, and no retired pair sits
   * beside it.
   *
   * On 2026-09-04 the block that had just been consolidated to "one pair
   * instead of a pile" still printed `assertions 2432/2432`, `tests 84/84` and
   * `assertions 2920/2920` in the sentence declaring them deleted, plus a
   * restatement of the live `assertions 2957/2957` and `line 99.54` one
   * paragraph down. A reader scanning for the tip's numbers saw four sets of
   * them and a sentence claiming three were gone. Name the log the retired run
   * wrote; never reprint its numbers.
   *
   * Scoped to this block on purpose: a wave row is a dated record of the gate
   * that shipped that wave, and must keep its figures.
   */
  it("the tip gate block prints one pair of numbers and no retired pair (error)", () => {
    const block = tipGateBlock(claude)
    assert.ok(block.start >= 0, "CLAUDE.md has no line starting `Gate lines`")
    assert.ok(
      block.end > block.start,
      "CLAUDE.md has no `Configure from the repo root` line after `Gate lines`"
    )
    const fences = block.lines.filter((l) => /^```/.test(l)).length
    assert.equal(fences, 2, `the tip gate block must hold exactly one fenced pair, found ${fences / 2}`)

    const banned = [
      [/assertions\s+\d+\s*\/\s*\d+/i, "a server assertion count"],
      [/\btests\s+\d+\s*\/\s*\d+/i, "a client test count"],
      [/\bline\s+\d+\.\d+/i, "a line-coverage figure"],
    ]
    const hits = []
    for (const { n, line } of outsideFences(block.lines, block.start)) {
      for (const [re, what] of banned) {
        const m = re.exec(line)
        if (m) hits.push(`CLAUDE.md:${n} prints ${what} (\`${m[0]}\`) outside the one fence`)
      }
    }
    assert.deepEqual(
      hits,
      [],
      "gate numbers belong in the fence and nowhere else in this block; cite the log instead:\n" +
        hits.join("\n")
    )
  })

  it("docs/HANDOFF.md lists exactly the verification items no brief has closed (error)", () => {
    const briefRows = []
    for (const rel of designBriefPaths()) {
      for (const row of verificationRows(read(rel))) briefRows.push({ ...row, rel })
    }
    assert.ok(briefRows.length >= 3, "no W-n verification rows parsed out of docs/design-brief-*.md")

    const byId = new Map()
    for (const row of briefRows) {
      const seen = byId.get(row.id)
      assert.ok(
        !seen || seen.rel === row.rel,
        `${row.id} is owned by two briefs, ${seen && seen.rel} and ${row.rel}; ids must be unique`
      )
      byId.set(row.id, row)
    }

    const open = [...byId.values()].filter((r) => !r.closed).map((r) => r.id).sort()
    const listed = verificationRows(handoff).map((r) => r.id).sort()
    const stale = listed.filter((id) => !open.includes(id))
    const missing = open.filter((id) => !listed.includes(id))
    const why = [
      ...stale.map(
        (id) => `${HANDOFF} lists ${id} as open work; ${byId.get(id).rel} marks it CLOSED`
      ),
      ...missing.map(
        (id) => `${byId.get(id).rel} leaves ${id} open; ${HANDOFF} does not list it`
      ),
    ]
    assert.deepEqual(why, [], why.join("\n"))
  })

  it("README.md does not keep a second ledger (error)", () => {
    // On 2026-12-06 README still said HEAD 9d9cc56, next wave 5, and a 95%
    // branch floor. CLAUDE.md is the ledger. The branch floor in the gate is
    // 94. A status page that copies either fact is stale the day it is written.
    const readme = read("README.md")
    const hits = []
    for (const claim of ROTTING_CLAIMS) {
      const m = claim.re.exec(readme)
      if (m) hits.push(`README.md: "${m[0].trim()}" - ${claim.why}`)
    }
    const head = readme.match(/\bHEAD\s+`?[0-9a-f]{7,40}`?/i)
    if (head) hits.push("README.md pins a current HEAD sha: " + head[0])
    if (waveIds(readme).length) hits.push("README.md carries a wave table; the ledger is CLAUDE.md")
    if (/\d+(?:\.\d+)?%\s+branch/i.test(readme)) {
      hits.push("README.md reprints a branch-coverage percent; the floor is the default in tools/verify.ps1")
    }
    if (/\bassertions\s+\d+\s*\/\s*\d+/i.test(readme)) {
      hits.push("README.md reprints an assertion count")
    }
    if (!/CLAUDE\.md/.test(readme)) hits.push("README.md must point at CLAUDE.md for the wave ledger")
    assert.deepEqual(hits, [], hits.join("\n"))
  })

  it("every docs path either file cites exists (boundary)", () => {
    const missing = []
    for (const [rel, text] of [
      [CLAUDE, claude],
      [HANDOFF, handoff],
    ]) {
      for (const p of citedDocPaths(text)) {
        if (!existsSync(join(root, p))) missing.push(`${rel} cites ${p}`)
      }
    }
    assert.deepEqual(missing, [], missing.join("\n"))
  })

  it("AGENTS.md points at CLAUDE.md and keeps no second ledger (error)", () => {
    const agents = read("AGENTS.md")
    const hits = []
    const head = agents.match(/\bHEAD\s+`?[0-9a-f]{7,40}`?/i)
    if (head) hits.push("AGENTS.md pins a current HEAD sha: " + head[0])
    if (waveIds(agents).length) hits.push("AGENTS.md carries a wave table")
    if (/\d+(?:\.\d+)?%\s+branch/i.test(agents)) hits.push("AGENTS.md reprints a branch-coverage percent")
    if (!/CLAUDE\.md/.test(agents)) hits.push("AGENTS.md must point at CLAUDE.md")
    assert.deepEqual(hits, [], hits.join("\n"))
  })
})
