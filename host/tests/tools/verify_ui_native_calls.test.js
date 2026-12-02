/**
 * Every native command in tools/verify-ui.ps1, and in every script that file
 * dot-sources, runs under a relaxed error preference, and there is exactly
 * one place that relaxes it.
 *
 * WHY THIS EXISTS
 * ---------------
 * Defect D-17. `tools/verify-ui.ps1` sets `$ErrorActionPreference = "Stop"` on
 * its third executable line. Windows PowerShell 5.1 turns a native command's
 * stderr into ErrorRecords whenever the enclosing pipeline redirects a stream -
 * `& verify-ui.ps1 *>&1 | Tee-Object`, `$out = & verify-ui.ps1 2>&1`, which is
 * how every logged run of this gate is invoked - and under "Stop" the first
 * such record is TERMINATING. cmake writes ordinary warnings to stderr, so the
 * gate died inside the configure step with no `FAIL` line at all. The output
 * ends mid-build and reads exactly like a build failure, which is the worst
 * possible way for a gate to fail: it accuses the tree of a fault the tree does
 * not have.
 *
 * Three call sites (`tst_module_path_pin`, `tst_artwork_channel_env`,
 * `check-qt-runtime`) and the ctest step had each saved and restored the
 * preference by hand, each with its own copy of the reason. The two `cmd /c`
 * sites, the two `python` sites, and four more `& powershell.exe` sites had
 * nothing. A rule kept in four comments and applied at half the sites is the
 * shape this repository keeps paying for, so the guard is structural: one
 * helper, and a test that every native call goes through it.
 *
 * The behavioural half runs the SHIPPED helper - the function body is extracted
 * from tools/verify-ui.ps1 itself, never retyped here - against a real
 * `powershell.exe` under the exact redirection shape that killed the gate. Its
 * negative control runs the same script with the helper removed and requires it
 * to die, so a harness that stopped reproducing the fault fails loudly instead
 * of passing vacuously.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, writeFileSync, mkdtempSync, rmSync } from "node:fs"
import { spawnSync } from "node:child_process"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const scriptPath = join(root, "tools/verify-ui.ps1")
const src = readFileSync(scriptPath, "utf8")

/** The name every native call must be wrapped in. */
const HELPER = "Invoke-Native"

/**
 * Source text with `#` comments blanked out, newlines kept, so a comment may
 * state this rule in the words it forbids and reported offsets stay true.
 * PowerShell has no block comment in this file; `<#` would need handling.
 */
function withoutComments(text) {
  return text.replace(/#[^\n]*/g, (m) => " ".repeat(m.length))
}

/** From the `{` at `open`, the index just past its matching `}`. */
function matchBrace(text, open) {
  let depth = 0
  for (let i = open; i < text.length; i++) {
    if (text[i] === "{") depth++
    else if (text[i] === "}") {
      depth--
      if (depth === 0) return i + 1
    }
  }
  throw new Error("unbalanced brace at " + open)
}

/** `[start, end)` of the helper's own `function Invoke-Native ... { }` body. */
function helperDefinitionRange(text) {
  const m = new RegExp("function\\s+" + HELPER + "\\b").exec(text)
  if (!m) return null
  const open = text.indexOf("{", m.index)
  assert.ok(open >= 0, "the " + HELPER + " definition has no body")
  return [m.index, matchBrace(text, open)]
}

/** `[start, end)` of every `Invoke-Native { ... }` call block. */
function helperCallRanges(text) {
  const out = []
  const re = new RegExp("(?<!function\\s)" + HELPER + "\\s*\\{", "g")
  for (const m of text.matchAll(re)) {
    const open = text.indexOf("{", m.index)
    out.push([m.index, matchBrace(text, open)])
  }
  return out
}

/**
 * Native invocations, as they are actually written in this script. A native
 * command is one Windows executes directly - it owns a real stderr handle, so
 * it is the only kind that can produce a NativeCommandError. `& $walkCheck` and
 * its siblings are PowerShell scripts run in-process and are deliberately not
 * on this list.
 */
const NATIVE_PATTERNS = [
  { name: "cmd /c", re: /(^|[;{]\s*|\n\s*)cmd\s+\/c\b/g },
  { name: "python", re: /(^|[;{]\s*|\n\s*)python\b/g },
  { name: "& powershell.exe", re: /&\s*powershell\.exe\b/g },
  { name: "& $CoverageExe", re: /&\s*\$CoverageExe\b/g },
]

function nativeCallSites(text) {
  const out = []
  for (const p of NATIVE_PATTERNS) {
    for (const m of text.matchAll(p.re)) {
      const at = m.index + (m[1] ? m[1].length : 0)
      out.push({
        name: p.name,
        index: at,
        line: text.slice(0, at).split("\n").length,
      })
    }
  }
  return out.sort((a, b) => a.index - b.index)
}

const stripped = withoutComments(src)

function sourcedGateTexts() {
  const out = [{ name: "verify-ui.ps1", text: stripped }]
  for (const m of src.matchAll(/^\.\s+\(Join-Path \$PSScriptRoot "([^"]+)"\)/gm)) {
    const rel = m[1].replace(/\\/g, "/")
    out.push({
      name: rel,
      text: withoutComments(readFileSync(join(root, "tools", rel), "utf8")),
    })
  }
  return out
}

const gateTexts = sourcedGateTexts()

describe("verify-ui.ps1 native calls (defect D-17)", () => {
  it("the gate still sets a Stop preference, or this rule is moot (expected)", () => {
    assert.match(
      stripped,
      /\$ErrorActionPreference\s*=\s*"Stop"/,
      "verify-ui.ps1 no longer sets Stop; re-read this test before deleting it"
    )
  })

  it("audits Invoke-Native in the orchestrator and every script it dot-sources (expected)", () => {
    const rels = [
      ...src.matchAll(/^\.\s+\(Join-Path \$PSScriptRoot "([^"]+)"\)/gm),
    ].map((m) => m[1].replace(/\\/g, "/"))
    for (const rel of [
      "gates/ui-static.ps1",
      "gates/ui-content.ps1",
      "toolchain.ps1",
      "build.ps1",
      "coverage.ps1",
    ]) {
      assert.ok(rels.includes(rel), "verify-ui.ps1 does not dot-source " + rel)
    }
    const names = gateTexts.map((g) => g.name)
    assert.ok(names.includes("verify-ui.ps1"))
    for (const rel of rels) {
      assert.ok(names.includes(rel), "native-call audit skipped " + rel)
      assert.ok(gateTexts.find((g) => g.name === rel).text.length > 0, rel)
    }
  })

  it("one helper exists to relax it (expected)", () => {
    assert.ok(
      helperDefinitionRange(stripped),
      "tools/verify-ui.ps1 defines no " +
        HELPER +
        " function; every native call is one cmake warning away from killing " +
        "the gate with no FAIL line"
    )
  })

  it("the script still makes native calls, so the sweep has subjects (expected)", () => {
    const count = gateTexts.reduce((n, g) => n + nativeCallSites(g.text).length, 0)
    assert.ok(
      count >= 8,
      "found fewer native call sites than this gate has steps - has the " +
        "invocation idiom changed out from under NATIVE_PATTERNS?"
    )
  })

  it("every native call sits inside the helper (expected)", () => {
    const outside = []
    for (const g of gateTexts) {
      const ranges = helperCallRanges(g.text)
      const def = helperDefinitionRange(g.text)
      for (const s of nativeCallSites(g.text)) {
        const inside = ranges.some(([a, b]) => s.index > a && s.index < b)
        const inDef = def && s.index > def[0] && s.index < def[1]
        if (!inside && !inDef) outside.push(`${s.name} at ${g.name}:${s.line}`)
      }
    }
    assert.deepEqual(
      outside,
      [],
      "these native calls run under the Stop preference and will kill the " +
        "gate silently on any stderr line: " + outside.join(", ")
    )
  })

  it("nothing else relaxes the preference by hand (expected)", () => {
    const copies = []
    for (const g of gateTexts) {
      const def = helperDefinitionRange(g.text)
      for (const m of g.text.matchAll(
        /\$ErrorActionPreference\s*=\s*"Continue"/g
      )) {
        if (def && m.index > def[0] && m.index < def[1]) continue
        copies.push(g.name + ":" + g.text.slice(0, m.index).split("\n").length)
      }
    }
    assert.deepEqual(
      copies,
      [],
      "a second author of the relaxed preference is how half the call sites " +
        "came to have none: " + copies.join(", ")
    )
  })
})

/* ------------------------------------------------------------------ */
/* The behavioural half: the shipped helper, a real powershell.exe.     */
/* ------------------------------------------------------------------ */

/** The helper's source text, lifted verbatim out of the gate script. */
function helperSource() {
  const def = helperDefinitionRange(stripped)
  assert.ok(def, "no " + HELPER + " to extract")
  // Slice the ORIGINAL source, not the comment-blanked copy, so the function
  // runs with its own reason attached.
  return src.slice(def[0], def[1])
}

/**
 * Run a small script under the redirection shape that killed the gate:
 * `& <script> *>&1 | Out-String` inside one powershell.exe session, which is
 * what a logged gate run does.
 */
function runUnderMergedStreams(body) {
  const dir = mkdtempSync(join(tmpdir(), "tp-d17-"))
  const file = join(dir, "case.ps1")
  try {
    writeFileSync(file, body, "ascii")
    const r = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-Command",
        // -Stream, not a bare Out-String: the plain form buffers every object
        // and emits at the end, so a terminating error swallows the lines the
        // script had already written and the control case cannot tell "died at
        // line 3" from "never ran".
        "& '" + file + "' *>&1 | Out-String -Stream",
      ],
      { encoding: "utf8", timeout: 120000 }
    )
    return (r.stdout || "") + (r.stderr || "")
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

/** A native command that writes a warning to stderr and exits with `code`. */
function stderrWriter(code) {
  return `cmd /c "echo cmake-style-warning 1>&2 & exit ${code}"`
}

describe("verify-ui.ps1 Invoke-Native under merged streams (defect D-17)", () => {
  it("the unguarded shape still dies, or the harness proves nothing (error)", () => {
    const out = runUnderMergedStreams(
      [
        '$ErrorActionPreference = "Stop"',
        "Write-Output MARK-START",
        stderrWriter(0),
        "Write-Output MARK-END",
      ].join("\r\n")
    )
    assert.match(out, /MARK-START/, "the control script never started")
    assert.match(
      out,
      /NativeCommandError/,
      "PowerShell no longer converts native stderr into an error record - the " +
        "fault D-17 describes cannot be reproduced here any more"
    )
    assert.doesNotMatch(
      out,
      /MARK-END/,
      "the unguarded native call survived; this harness no longer reproduces " +
        "the defect, so the passing case below is vacuous"
    )
  })

  it("the shipped helper survives a native stderr line (expected)", () => {
    const out = runUnderMergedStreams(
      [
        '$ErrorActionPreference = "Stop"',
        helperSource(),
        "Write-Output MARK-START",
        `${HELPER} { ${stderrWriter(0)} }`,
        "Write-Output MARK-END",
      ].join("\r\n")
    )
    assert.match(out, /MARK-START/, "the guarded script never started")
    assert.match(
      out,
      /MARK-END/,
      "the shipped " +
        HELPER +
        " did not survive a native stderr line under merged streams:\n" +
        out
    )
  })

  it("it passes the child's exit code back to the caller (expected)", () => {
    const out = runUnderMergedStreams(
      [
        '$ErrorActionPreference = "Stop"',
        helperSource(),
        `${HELPER} { ${stderrWriter(7)} }`,
        'Write-Output "MARK-EXIT=$LASTEXITCODE"',
      ].join("\r\n")
    )
    assert.match(
      out,
      /MARK-EXIT=7/,
      "every step of the gate reads $LASTEXITCODE after its native call; the " +
        "helper must not eat it:\n" + out
    )
  })

  it("it restores the Stop preference afterwards (expected)", () => {
    const out = runUnderMergedStreams(
      [
        '$ErrorActionPreference = "Stop"',
        helperSource(),
        `${HELPER} { ${stderrWriter(0)} }`,
        'Write-Output "MARK-PREF=$ErrorActionPreference"',
      ].join("\r\n")
    )
    assert.match(
      out,
      /MARK-PREF=Stop/,
      "the helper leaked a relaxed preference into the rest of the gate, so a " +
        "cmdlet failure after the first native call would stop failing closed:\n" +
        out
    )
  })

  it("it restores the preference even when the body throws (error)", () => {
    const out = runUnderMergedStreams(
      [
        '$ErrorActionPreference = "Stop"',
        helperSource(),
        `try { ${HELPER} { throw "boom" } } catch { Write-Output MARK-CAUGHT }`,
        'Write-Output "MARK-PREF=$ErrorActionPreference"',
      ].join("\r\n")
    )
    assert.match(out, /MARK-CAUGHT/, "the throw did not reach the caller")
    assert.match(
      out,
      /MARK-PREF=Stop/,
      "a throwing body left the preference relaxed:\n" + out
    )
  })

  it("it reads variables from the gate's own scope (expected)", () => {
    // Every real call site closes over a script-scope variable - $cmdPath,
    // $CoverageExe, $covArgs. A helper that ran the block in an isolated
    // session state would pass the tests above and fail on every real step.
    const out = runUnderMergedStreams(
      [
        '$ErrorActionPreference = "Stop"',
        helperSource(),
        '$Payload = "from-gate-scope"',
        `${HELPER} { cmd /c "echo $Payload" }`,
        "Write-Output MARK-END",
      ].join("\r\n")
    )
    assert.match(out, /from-gate-scope/, "the block could not see $Payload:\n" + out)
    assert.match(out, /MARK-END/, "the scope case did not finish:\n" + out)
  })
})
