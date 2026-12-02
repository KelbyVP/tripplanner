/**
 * The branch number the gate prints must be the same number twice.
 *
 * WHY THIS EXISTS
 * ---------------
 * Defect D-20. On an unchanged tree, `tools/verify.ps1` reported branch
 * coverage of 95.00 on one run and 95.04 on the next, with the floor at 95.
 * A gate that can go red without a code change is not evidence of anything.
 *
 * The cause is not the include list and not the sampler. The suite runs under
 * node's default per-file PROCESS isolation, so every test file is a child
 * that writes its own V8 coverage JSON named `coverage-<pid>-<ms>-0.json`, and
 * the parent merges them. The children are deterministic - three runs of the
 * same seven files produced the identical shape multiset for
 * `reminders_lib.js` (`13:13 13:13 13:13 13:31 13:49 15:137`, functions:ranges),
 * and one child alone is stable five runs out of five. What differs is that a
 * child which only `require`s a module reports 13 coarse function ranges while
 * the child that exercises it reports 137 detailed ones, and node's merge of
 * two different shapes for one script depends on the order the files are read.
 * That order follows the pid in the filename, which the OS assigns.
 *
 * So the merge is done here instead, in two commutative passes: pass 1 takes
 * the FINEST shape any process reported for a function as that function's
 * canonical shape, ties broken on the shape's own boundaries; pass 2 asks
 * every process what count was in force over each canonical range - the count
 * of the smallest range containing it - and sums. Reading the same files in
 * any order gives the same number, and that is what the first describe below
 * pins - it is the defect, written down.
 *
 * A plain union of raw ranges was the first cut and is wrong, not merely
 * different: it double-counts a coarse process's enclosing range against a
 * fine process's split of it, and reads a coarse process's silence about an
 * inner block as a miss. It scored the tree 91.46 where node scored 95.02.
 * The second describe below pins that distinction so the union cannot come
 * back as a simplification.
 *
 * Node's branch metric is every range in every function, covered when
 * count > 0. That is reproduced exactly (a two-file subset node scored 71.94
 * has 100 covered ranges of 139; 100/139 = 71.94), so the floor keeps its
 * meaning.
 *
 * Line and function coverage are NOT computed here. Both were stable across
 * every run of the investigation, and re-deriving V8 offsets into line numbers
 * could only introduce a wrong number into the project's primary gate.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, writeFileSync, mkdirSync, rmSync, readFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { pathToFileURL } from "node:url"
import { execFileSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"
import {
  readCoverageDir,
  readIncludes,
  mergeProcessResults,
  branchTotals,
  reportFor,
  runCli,
} from "../../tools/coverage-branches.mjs"

const root = repoRoot()

/** A V8 script coverage entry for `rel`, from `[start, end, count]` triples. */
function script(rel, functions) {
  return {
    scriptId: "1",
    url: pathToFileURL(join(root, rel)).href,
    functions: functions.map((fn) => ({
      functionName: fn.name,
      isBlockCoverage: true,
      ranges: fn.ranges.map(([startOffset, endOffset, count]) => ({
        startOffset,
        endOffset,
        count,
      })),
    })),
  }
}

/** One process's coverage file body. */
function processResult(...scripts) {
  return { result: scripts }
}

/**
 * The real shape mismatch, reduced: one child only required the module (a
 * single coarse range per function, never taken), one child exercised it (the
 * same function split into blocks).
 */
const coarse = processResult(
  script("host/pb_hooks/reminders/reminders_lib.js", [
    { name: "buildPassportTripPrompts", ranges: [[100, 400, 0]] },
  ]),
)
const detailed = processResult(
  script("host/pb_hooks/reminders/reminders_lib.js", [
    {
      name: "buildPassportTripPrompts",
      ranges: [
        [100, 400, 3],
        [180, 220, 0],
        [240, 260, 2],
      ],
    },
  ]),
)
const includes = ["host/pb_hooks/reminders/reminders_lib.js"]

function tempDir() {
  return mkdtempSync(join(tmpdir(), "tp-cov-"))
}

describe("coverage-branches: the merge is order-independent", () => {
  it("scores the same shapes the same way in either order (D-20)", () => {
    const forward = branchTotals([coarse, detailed], includes)
    const backward = branchTotals([detailed, coarse], includes)
    assert.deepEqual(backward, forward)
    // The detailed shape is the finer of the two, so it is the denominator:
    // 3 ranges, 2 of them taken.
    assert.equal(forward.total, 3)
    assert.equal(forward.covered, 2)
  })

  it("is order-independent across many processes and scripts", () => {
    const other = processResult(
      script("host/tools/asset-lease-lib.mjs", [
        { name: "canLease", ranges: [[0, 90, 1], [10, 20, 0]] },
      ]),
    )
    const both = [...includes, "host/tools/asset-lease-lib.mjs"]
    const a = branchTotals([coarse, detailed, other], both)
    const b = branchTotals([other, detailed, coarse], both)
    const c = branchTotals([detailed, other, coarse], both)
    assert.deepEqual(b, a)
    assert.deepEqual(c, a)
    assert.equal(a.total, 5)
    assert.equal(a.covered, 3)
  })

  it("counts a range once however many processes report it", () => {
    const totals = branchTotals([detailed, detailed, detailed], includes)
    assert.equal(totals.total, 3)
    assert.equal(totals.covered, 2)
  })

  it("covers a range that any one process took", () => {
    const took = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [
        {
          name: "buildPassportTripPrompts",
          ranges: [
            [100, 400, 1],
            [180, 220, 7],
            [240, 260, 0],
          ],
        },
      ]),
    )
    const totals = branchTotals([detailed, took], includes)
    assert.equal(totals.total, 3)
    assert.equal(totals.covered, 3)
  })

  it("keeps two functions of the same name at different offsets apart", () => {
    const twin = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [
        { name: "watchOffsets", ranges: [[10, 40, 1]] },
        { name: "watchOffsets", ranges: [[50, 80, 0]] },
      ]),
    )
    const totals = branchTotals([twin], includes)
    assert.equal(totals.total, 2)
    assert.equal(totals.covered, 1)
  })
})

describe("coverage-branches: a coarse process is silence, not a miss", () => {
  // V8 emits a range only where a block's count differs from the block around
  // it, so a process that ran the whole function reports FEWER ranges, not
  // more. Reading its missing ranges as zero scored the tree 91.46 where node
  // scored 95.02 - the first cut of this file did exactly that.
  const ranParent = processResult(
    script("host/pb_hooks/reminders/reminders_lib.js", [
      { name: "f", ranges: [[100, 400, 5]] },
    ]),
  )
  const splitInner = processResult(
    script("host/pb_hooks/reminders/reminders_lib.js", [
      { name: "f", ranges: [[100, 400, 0], [180, 220, 0]] },
    ]),
  )

  it("takes the enclosing count where a process reported no inner range", () => {
    const totals = branchTotals([ranParent, splitInner], includes)
    assert.equal(totals.total, 2)
    assert.equal(totals.covered, 2)
  })

  it("still misses a range no process ever reached", () => {
    const alsoZero = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [
        { name: "f", ranges: [[100, 400, 9]] },
      ]),
    )
    const neverRan = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [
        { name: "f", ranges: [[100, 400, 0], [180, 220, 0]] },
      ]),
    )
    // The parent ran in one process and not the other, and the inner block was
    // reported zero where it was reported at all - but the process that ran the
    // parent never split it, so the inner block ran there too.
    assert.equal(branchTotals([alsoZero, neverRan], includes).covered, 2)
    // With no process that ran the parent, nothing covers the inner block.
    assert.equal(branchTotals([neverRan], includes).covered, 0)
  })

  it("takes the finest shape as the denominator, in either order", () => {
    const fine = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [
        { name: "f", ranges: [[100, 400, 1], [180, 220, 0], [300, 320, 0], [360, 380, 0]] },
      ]),
    )
    const a = branchTotals([ranParent, splitInner, fine], includes)
    const b = branchTotals([fine, ranParent, splitInner], includes)
    assert.deepEqual(b, a)
    assert.equal(a.total, 4)
  })

  it("breaks a tie between equal-sized shapes on their own boundaries", () => {
    const left = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [
        { name: "f", ranges: [[100, 400, 1], [110, 120, 0]] },
      ]),
    )
    const right = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [
        { name: "f", ranges: [[100, 400, 1], [200, 210, 0]] },
      ]),
    )
    const a = branchTotals([left, right], includes)
    const b = branchTotals([right, left], includes)
    assert.deepEqual(b, a)
    // "100:400,110:120," sorts before "100:400,200:210,", so the left shape wins
    // both ways round. Its inner block ran in the right-hand process, which
    // never split it, so both ranges are covered.
    assert.equal(a.total, 2)
    assert.equal(a.covered, 2)
  })

  it("reads the processes twice when given a function that makes the iterable", () => {
    const totals = branchTotals(function* () {
      yield ranParent
      yield splitInner
    }, includes)
    assert.equal(totals.total, 2)
    assert.equal(totals.covered, 2)
  })
})

describe("coverage-branches: node's own branch metric", () => {
  it("counts every range, root ranges included", () => {
    // 100 covered of 139 is what node printed as 71.94 for reminders_lib.js.
    const ranges = []
    for (let i = 0; i < 139; i++) ranges.push([i * 10, i * 10 + 5, i < 100 ? 1 : 0])
    const one = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [{ name: "f", ranges }]),
    )
    const totals = branchTotals([one], includes)
    assert.equal(totals.total, 139)
    assert.equal(totals.covered, 100)
    assert.equal(totals.display, "71.94")
  })

  it("reports per-file rows so the gate can name what is under the floor", () => {
    const other = processResult(
      script("host/tools/asset-lease-lib.mjs", [
        { name: "canLease", ranges: [[0, 90, 1], [10, 20, 0]] },
      ]),
    )
    const totals = branchTotals([detailed, other], [...includes, "host/tools/asset-lease-lib.mjs"])
    const rows = new Map(totals.files.map((f) => [f.path, f]))
    assert.deepEqual(rows.get("host/pb_hooks/reminders/reminders_lib.js"), {
      path: "host/pb_hooks/reminders/reminders_lib.js",
      total: 3,
      covered: 2,
      branch: (2 / 3) * 100,
      display: "66.67",
    })
    assert.equal(rows.get("host/tools/asset-lease-lib.mjs").display, "50.00")
  })

  it("keeps full precision for the comparison and rounds only for display", () => {
    // 23749/25000 is 94.996 percent. It DISPLAYS as 95.00 and is still under a
    // 95 floor: the gate compares `branch`, never the rounded string, so a run
    // cannot round its way over the floor.
    const ranges = []
    for (let i = 0; i < 25000; i++) ranges.push([i * 10, i * 10 + 5, i < 23749 ? 1 : 0])
    const one = processResult(
      script("host/pb_hooks/reminders/reminders_lib.js", [{ name: "f", ranges }]),
    )
    const totals = branchTotals([one], includes)
    assert.equal(totals.display, "95.00")
    assert.ok(Math.abs(totals.branch - 94.996) < 1e-9)
    assert.ok(totals.branch < 95, "94.996 must not round its way over a 95 floor")
  })
})

describe("coverage-branches: only the gate's own include list counts", () => {
  it("ignores a script the include list does not name", () => {
    const outside = processResult(
      script("host/tools/comfy-lifecycle.mjs", [{ name: "f", ranges: [[0, 10, 0]] }]),
    )
    const totals = branchTotals([detailed, outside], includes)
    assert.equal(totals.total, 3)
    assert.equal(totals.files.length, 1)
  })

  it("ignores node internals and node_modules, which carry no file path", () => {
    const internal = { result: [{ scriptId: "2", url: "node:internal/test_runner/harness", functions: [] }] }
    const bare = { result: [{ scriptId: "3", url: "", functions: [] }] }
    const totals = branchTotals([detailed, internal, bare], includes)
    assert.equal(totals.total, 3)
  })

  it("reads the include list the gate writes, one path per line", () => {
    const dir = tempDir()
    try {
      const p = join(dir, "includes.txt")
      writeFileSync(p, "host/pb_hooks/reminders/reminders_lib.js\r\n\r\nhost/tools/asset-lease-lib.mjs\n")
      assert.deepEqual(readIncludes(p), [
        "host/pb_hooks/reminders/reminders_lib.js",
        "host/tools/asset-lease-lib.mjs",
      ])
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("refuses an empty include list rather than scoring nothing as 100", () => {
    assert.throws(() => branchTotals([detailed], []), /include list is empty/)
  })

  it("refuses a run where no included file was measured at all", () => {
    const outside = processResult(
      script("host/tools/comfy-lifecycle.mjs", [{ name: "f", ranges: [[0, 10, 0]] }]),
    )
    assert.throws(() => branchTotals([outside], includes), /no included file/)
  })
})

describe("coverage-branches: reading the directory fails closed", () => {
  it("reads every coverage json in the directory", () => {
    const dir = tempDir()
    try {
      writeFileSync(join(dir, "coverage-2-1-0.json"), JSON.stringify(detailed))
      writeFileSync(join(dir, "coverage-1-1-0.json"), JSON.stringify(coarse))
      const results = [...readCoverageDir(dir)]
      assert.equal(results.length, 2)
      assert.equal(branchTotals(results, includes).total, 3)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("refuses a directory that does not exist", () => {
    assert.throws(() => [...readCoverageDir(join(tmpdir(), "tp-cov-missing-xyz"))], /coverage directory/)
  })

  it("refuses a directory with no coverage file in it", () => {
    const dir = tempDir()
    try {
      mkdirSync(join(dir, "sub"))
      writeFileSync(join(dir, "notes.txt"), "hello")
      assert.throws(() => [...readCoverageDir(dir)], /no coverage files/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("steps over a directory that happens to end in .json", () => {
    const dir = tempDir()
    try {
      mkdirSync(join(dir, "coverage-0-0-0.json"))
      writeFileSync(join(dir, "coverage-1-1-0.json"), JSON.stringify(detailed))
      assert.equal([...readCoverageDir(dir)].length, 1)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("refuses a coverage file it cannot parse, naming it", () => {
    const dir = tempDir()
    try {
      writeFileSync(join(dir, "coverage-1-1-0.json"), "{not json")
      assert.throws(() => [...readCoverageDir(dir)], /coverage-1-1-0\.json/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("refuses a coverage file with no result array", () => {
    const dir = tempDir()
    try {
      writeFileSync(join(dir, "coverage-1-1-0.json"), JSON.stringify({ nope: true }))
      assert.throws(() => [...readCoverageDir(dir)], /result/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("coverage-branches: the merge itself", () => {
  it("returns one entry per script, keyed by repo-relative path", () => {
    const merged = mergeProcessResults([coarse, detailed], new Set(includes))
    assert.deepEqual([...merged.keys()], ["host/pb_hooks/reminders/reminders_lib.js"])
    assert.equal(merged.get("host/pb_hooks/reminders/reminders_lib.js").size, 1)
  })

  it("sums the counts a range was given by each process", () => {
    const merged = mergeProcessResults([coarse, detailed, detailed], new Set(includes))
    const fn = [...merged.get("host/pb_hooks/reminders/reminders_lib.js").values()][0]
    assert.equal(fn.get("100:400"), 6)
    assert.equal(fn.get("180:220"), 0)
  })

  it("skips a script entry with no functions", () => {
    const empty = processResult(script("host/pb_hooks/reminders/reminders_lib.js", []))
    const merged = mergeProcessResults([empty], new Set(includes))
    assert.equal(merged.size, 0)
  })

  it("skips a script entry whose functions key is absent", () => {
    const bare = { result: [{ scriptId: "4", url: pathToFileURL(join(root, includes[0])).href }] }
    assert.equal(mergeProcessResults([bare], new Set(includes)).size, 0)
  })

  it("skips a function with no ranges, and reads a range with no count as zero", () => {
    const odd = {
      result: [
        {
          scriptId: "5",
          url: pathToFileURL(join(root, includes[0])).href,
          functions: [
            { functionName: "empty", ranges: [] },
            { functionName: "noCount", ranges: [{ startOffset: 1, endOffset: 2 }] },
          ],
        },
      ],
    }
    const totals = branchTotals([odd], includes)
    assert.equal(totals.total, 1)
    assert.equal(totals.covered, 0)
  })

  it("steps over a url that claims to be a file and is not one", () => {
    const bad = { result: [{ scriptId: "6", url: "file:", functions: [] }] }
    assert.equal(mergeProcessResults([bad, detailed], new Set(includes)).size, 1)
  })
})

describe("coverage-branches: the CLI the gate calls", () => {
  it("prints the report as json and exits 0", () => {
    const dir = tempDir()
    try {
      writeFileSync(join(dir, "coverage-1-1-0.json"), JSON.stringify(detailed))
      const inc = join(dir, "includes.txt")
      writeFileSync(inc, includes.join("\n"))
      const lines = []
      const code = runCli(["--dir", dir, "--includes", inc], (s) => lines.push(s))
      assert.equal(code, 0)
      const parsed = JSON.parse(lines.join(""))
      assert.equal(parsed.display, "66.67")
      assert.equal(parsed.total, 3)
      assert.equal(parsed.files.length, 1)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("exits 1 with the reason when the directory is unreadable", () => {
    const dir = tempDir()
    try {
      const inc = join(dir, "includes.txt")
      writeFileSync(inc, includes.join("\n"))
      const lines = []
      const code = runCli(
        ["--dir", join(tmpdir(), "tp-cov-missing-xyz"), "--includes", inc],
        (s) => lines.push(s),
      )
      assert.equal(code, 1)
      assert.match(lines.join(""), /coverage directory/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("names the include list, not the coverage directory, when the list is gone", () => {
    const lines = []
    const code = runCli(
      ["--dir", tmpdir(), "--includes", join(tmpdir(), "tp-cov-no-list-xyz.txt")],
      (s) => lines.push(s),
    )
    assert.equal(code, 1)
    assert.match(lines.join(""), /include list/)
  })

  it("exits 1 when a required flag is missing", () => {
    const lines = []
    assert.equal(runCli(["--dir", "x"], (s) => lines.push(s)), 1)
    assert.match(lines.join(""), /--includes/)
  })

  it("exits 1 when --dir is absent, and when it is given with no value", () => {
    const a = []
    assert.equal(runCli([], (s) => a.push(s)), 1)
    assert.match(a.join(""), /--dir/)
    const b = []
    assert.equal(runCli(["--dir"], (s) => b.push(s)), 1)
    assert.match(b.join(""), /--dir/)
  })

  it("exits 1 when --includes is given with no value", () => {
    const lines = []
    assert.equal(runCli(["--dir", "x", "--includes"], (s) => lines.push(s)), 1)
    assert.match(lines.join(""), /--includes/)
  })

  it("runs as a script and prints the same json", () => {
    const dir = tempDir()
    try {
      writeFileSync(join(dir, "coverage-1-1-0.json"), JSON.stringify(detailed))
      const inc = join(dir, "includes.txt")
      writeFileSync(inc, includes.join("\n"))
      const out = execFileSync(
        process.execPath,
        [join(root, "host/tools/coverage-branches.mjs"), "--dir", dir, "--includes", inc],
        { encoding: "utf8" },
      )
      assert.equal(JSON.parse(out).display, "66.67")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("formats a report line the gate can print", () => {
    assert.equal(reportFor(branchTotals([detailed], includes)), "branch 66.67 (2/3 ranges)")
  })
})

describe("coverage-branches: the header describes the merge that shipped", () => {
  // The first cut of this tool WAS a plain union of raw ranges, and its header
  // said so. The union is wrong, not merely different - it counts a coarse
  // process's [100,400) alongside a fine process's [100,180) + [180,400), and
  // reads a coarse process's silence about an inner block as a miss. It scored
  // the tree 91.46 where node scored 95.02. The union was replaced by the two
  // passes below, and a header still promising a union sends the next person to
  // reimplement the wrong algorithm and hands them a red gate they cannot
  // explain. So the header is pinned to the mechanism that actually runs.
  const tool = readFileSync(join(root, "host/tools/coverage-branches.mjs"), "utf8")
  // The header is everything above the first import. If that marker ever goes
  // missing, `indexOf` returns -1 and `slice(0, -1)` would hand the whole file
  // to the assertions below - which would keep passing on prose that is no
  // longer a header at all. So the boundary is asserted, not assumed.
  const firstImport = tool.indexOf("\nimport ")
  const header = firstImport > 0 ? tool.slice(0, firstImport) : ""

  it("has a header block above the first import", () => {
    assert.ok(firstImport > 0, "no import found: the header boundary is gone")
    assert.match(header, /^\/\*\*/)
    assert.match(header, /\*\/\s*$/)
  })

  it("does not promise a plain union of ranges", () => {
    // An alternation, not the one phrasing that happened to be there. The first
    // cut of the matching guard on verify.ps1 was written against a single
    // passage and was blind to a second copy three hundred lines away, which is
    // how the stale text reached four files. The header must still be free to
    // say a union was TRIED and is wrong - that record is the point - so the ban
    // is on asserting the merge does one, not on the word.
    assert.doesNotMatch(header, /\bmerge\b[^.]{0,40}\bis a union\b/i)
    assert.doesNotMatch(header, /\bunions the\b/i)
    assert.doesNotMatch(header, /\bby union\b/i)
  })

  it("says in as many words that the merge is not a union", () => {
    // The 91.46 below survives on its own if someone rewrites the paragraph
    // around it. The rejection has to be a sentence, not a number.
    assert.match(header, /not a plain union/i)
  })

  it("names pass 1: the finest shape any process produced", () => {
    assert.match(header, /finest/i)
  })

  it("names pass 2: the count of the smallest range containing a region", () => {
    assert.match(header, /smallest range containing/i)
  })

  it("records what the rejected union measured, so it is not re-derived", () => {
    assert.match(header, /91\.46/)
  })
})

describe("coverage-branches: the gate actually uses it", () => {
  const src = readFileSync(join(root, "tools/verify.ps1"), "utf8")

  it("verify.ps1 keeps the raw per-process coverage and reads it back", () => {
    assert.match(src, /NODE_V8_COVERAGE/)
    assert.match(src, /coverage-branches\.mjs/)
  })

  it("verify.ps1 gates the branch floor on the deterministic number", () => {
    // The comparison must be against the tool's value, not node's table.
    assert.match(src, /\$branchCov\s*=\s*\[double\]\$covJson\.branch/)
    assert.match(src, /\$branchCov -lt \$MinBranchCoverage/)
  })

  it("verify.ps1 fails closed if the tool cannot produce a number", () => {
    assert.match(src, /deterministic branch coverage/)
  })

  it("verify.ps1 states why node's own branch column is not the gated one", () => {
    assert.match(src, /D-20/)
  })

  it("verify.ps1 does not describe the merge as a union either", () => {
    // The same false description lived in FOUR places at once: this script
    // twice (the help block and the comment beside the call), the tool, and the
    // tool's own test. A reader who opens the gate first is the one most likely
    // to act on it, so the gate's comments are pinned too - and the ban is on
    // the phrase anywhere in the file, not on one passage, because the first
    // cut of this guard was written against one passage and missed the other.
    assert.doesNotMatch(src, /by union/i)
  })

  it("verify.ps1 names both passes of the merge it gates on", () => {
    assert.match(src, /finest shape/i)
    assert.match(src, /by containment|smallest range containing|count was in force/i)
  })
})
