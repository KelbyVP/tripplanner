/**
 * The gate reads its own verdict off node:test's TAP summary. That parse must
 * read the SUMMARY and nothing else.
 *
 * WHY THIS EXISTS
 * ---------------
 * The three regexes were `(?m)(?:^#\s*)?pass\s+(\d+)` and its siblings, with
 * the `# ` prefix OPTIONAL, and PowerShell's `-match` is case-insensitive. So
 * the first text anywhere in 24000 lines of TAP that looked like "pass <n>"
 * won - including a test NAME. On 2026-09-04 a suite named "... (D-3, 6.9 pass
 * 1)" set the gate's pass count to 1, and a green run of 3150/3150 failed as
 * `pass=1 tests=3150`.
 *
 * The reason line then made it worse: with no `not ok` to quote, the script
 * scraped the first "Error: " in the output and reported `FAIL  database is
 * locked` - a diagnostic printed by a test that PASSED. Two whole gate runs
 * were spent chasing a database lock that never happened.
 *
 * Both are parse defects in the gate, not in the suite that tripped them, and a
 * gate that misreads its own summary can fail green work or - the same bug in
 * the other direction, if a name reads "fail 0" - pass red work. Read-only: it
 * parses the script rather than running it.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const src = readFileSync(join(repoRoot(), "tools/verify.ps1"), "utf8")

/**
 * The pattern the script matches `$outText` against for one summary key, as a
 * JS RegExp with PowerShell's matching flags: `-match` is case-insensitive, and
 * the inline `(?m)` is multiline.
 */
function summaryPattern(key) {
  const re = new RegExp(
    "\\$outText -match '([^']*" + key + "[^']*)'\\s*\\)\\s*\\{\\s*\\$" + key
  )
  const found = re.exec(src)
  assert.ok(found, "verify.ps1 no longer matches $outText for " + key)
  return new RegExp(found[1].replace("(?m)", ""), "mi")
}

/** node:test's tap reporter, over a suite whose NAME carries the trap. */
const tap = [
  "TAP version 13",
  "# Subtest: resolution - what ends a contest (D-3, 6.9 pass 1)",
  "    # Subtest: an informed write proposes (expected)",
  "    ok 1 - an informed write proposes (expected)",
  "ok 655 - resolution - what ends a contest (D-3, 6.9 pass 1)",
  "1..655",
  "# tests 3150",
  "# suites 616",
  "# pass 3150",
  "# fail 0",
  "# cancelled 0",
  "# skipped 0",
  "# todo 0",
  "# duration_ms 68995.0286",
].join("\n")

describe("the gate's node:test summary parse", () => {
  it("reads the summary counts, not a test name that looks like one (expected)", () => {
    for (const [key, want] of [["pass", "3150"], ["fail", "0"], ["tests", "3150"]]) {
      const found = summaryPattern(key).exec(tap)
      assert.ok(found, "no " + key + " count parsed from the tap summary")
      assert.equal(found[1], want, key + " was read off something other than the summary")
    }
  })

  it("anchors every summary pattern to a whole comment line (expected)", () => {
    // The anchors ARE the fix: an optional prefix lets any prose win, and no
    // trailing anchor lets "# passes 12" answer for "pass".
    for (const key of ["pass", "fail", "tests"]) {
      const pattern = summaryPattern(key).source
      assert.ok(
        pattern.startsWith("^#"),
        key + " pattern must start at a TAP comment line: " + pattern
      )
      assert.ok(pattern.endsWith("$"), key + " pattern must end the line: " + pattern)
    }
  })

  it("refuses a summary that is absent or malformed (error)", () => {
    for (const key of ["pass", "fail", "tests"]) {
      const pattern = summaryPattern(key)
      assert.equal(pattern.exec("ok 1 - a test called " + key + " 9"), null)
      assert.equal(pattern.exec("#" + key + "9"), null)
    }
    // "# tests 3150" must not answer for "pass", and "# passes 12" answers for
    // nothing at all.
    assert.equal(summaryPattern("pass").exec("# passes 12"), null)
    assert.equal(summaryPattern("fail").exec("# failures 12"), null)
  })

  it("never reports a passing test's diagnostic as the reason a run failed (error)", () => {
    // `# denorm: findRecordById failed for tasks/r1: Error: database is locked`
    // is a diagnostic from a test that passes. Quoting it as the failure reason
    // sends the next reader after a fault that is not there.
    assert.ok(
      !/-match "Error: /.test(src),
      "verify.ps1 scrapes a generic 'Error: ' as the failure reason again"
    )
    assert.ok(
      /-match "not ok \\d\+ - /.test(src),
      "verify.ps1 must still quote the first failing TAP line as the reason"
    )
  })
})
