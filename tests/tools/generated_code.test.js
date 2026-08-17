/**
 * Gap C10: a registration script generated tools/run-deliver-notices.ps1 at
 * run time, so generated code landed in a source directory. Generated files
 * belong in a runtime directory.
 *
 * Scope: the PowerShell scripts under tools/. The pack-twin tools write
 * checked-in twins with an explicit --write flag and are a different subject.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { spawnSync } from "node:child_process"
import { existsSync, readdirSync, readFileSync, statSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const toolsDir = join(root, "tools")

const WRITE_CMDLETS = /\b(Set-Content|Out-File|Add-Content)\b([^\r\n]*)/g

function psScripts(dir) {
  const out = []
  for (const name of readdirSync(dir)) {
    const full = join(dir, name)
    if (statSync(full).isDirectory()) out.push(...psScripts(full))
    else if (name.toLowerCase().endsWith(".ps1")) out.push(full)
  }
  return out
}

/** Last-wins map of `$name = <expression>` in a script. */
function assignments(src) {
  const map = new Map()
  const re = /^[ \t]*\$([A-Za-z_][A-Za-z0-9_]*)[ \t]*=[ \t]*(.+?)[ \t]*$/gm
  let m
  while ((m = re.exec(src)) !== null) map.set(m[1], m[2])
  return map
}

/** Substitute `$name` from the map. `$env:X` is left alone. */
function expand(expr, map, depth) {
  const level = depth || 0
  if (level > 8) return expr
  return expr.replace(/\$([A-Za-z_][A-Za-z0-9_]*)(?!:)/g, (whole, name) => {
    if (!map.has(name)) return whole
    return expand(map.get(name), map, level + 1)
  })
}

/** The path each write cmdlet targets, resolved as far as the script allows. */
function writeTargets(src) {
  const map = assignments(src)
  const targets = []
  let m
  WRITE_CMDLETS.lastIndex = 0
  while ((m = WRITE_CMDLETS.exec(src)) !== null) {
    const tail = m[2]
    let raw = null
    const named = tail.match(/-(?:Path|FilePath|LiteralPath)[ \t]+(\S+)/)
    if (named) {
      raw = named[1]
    } else {
      const positional = tail.match(/^[ \t]+([^-\s][^\s]*)/)
      if (positional) raw = positional[1]
    }
    targets.push({ cmdlet: m[1], raw: raw, resolved: raw ? expand(raw, map) : null })
  }
  return targets
}

describe("no PowerShell script generates code into tools/ (gap C10)", () => {
  const scripts = psScripts(toolsDir)

  it("tools/ holds at least the known registration scripts (expected)", () => {
    assert.ok(scripts.length >= 5, "found " + scripts.length + " scripts")
    assert.ok(scripts.some((s) => s.endsWith("register-deliver-task.ps1")))
    assert.ok(scripts.some((s) => s.endsWith("register-artwork-worker.ps1")))
  })

  it("every write cmdlet targets a path outside tools/ (expected)", () => {
    let checked = 0
    for (const file of scripts) {
      const src = readFileSync(file, "utf8")
      for (const t of writeTargets(src)) {
        assert.ok(
          t.resolved,
          "could not read the target of " + t.cmdlet + " in " + file
        )
        checked++
        assert.doesNotMatch(
          t.resolved,
          /tools[\\/]/i,
          file + " writes " + t.raw + " (" + t.resolved + ") into a source directory"
        )
      }
    }
    assert.ok(checked > 0, "no write cmdlet found; the scan is not doing its job")
  })

  it("the generated deliver runner is not in the source tree (edge)", () => {
    assert.equal(existsSync(join(toolsDir, "run-deliver-notices.ps1")), false)
    const src = readFileSync(join(toolsDir, "register-deliver-task.ps1"), "utf8")
    assert.doesNotMatch(src, /tools\\run-deliver-notices\.ps1/)
    assert.match(src, /run-deliver-notices\.ps1/)
  })

  it("the deliver host comes from the environment (expected)", () => {
    const src = readFileSync(join(toolsDir, "register-deliver-task.ps1"), "utf8")
    assert.match(src, /Get-TpEnv\s+"TP_URL"/)
    assert.match(src, /Esc-Single \$url/)
    assert.match(src, /\$env:TP_URL = '\$\(Esc-Single \$url\)'/)
    assert.doesNotMatch(src, /100\.102\.12\.105/)
    assert.match(src, /TP_URL required/)
  })

  it("the generated deliver runner stamps the operator TP_URL (expected)", () => {
    const src = readFileSync(join(toolsDir, "register-deliver-task.ps1"), "utf8")
    assert.doesNotMatch(src, /100\.102\.12\.105/)
    const operatorUrl = "http://operator-test.example:18091"
    const env = { ...process.env, TP_URL: operatorUrl }
    const r = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        join(toolsDir, "register-deliver-task.ps1"),
        "-PrintRunner",
      ],
      { encoding: "utf8", timeout: 15000, env }
    )
    assert.equal(
      r.status,
      0,
      "PrintRunner stdout=" + r.stdout + " stderr=" + r.stderr
    )
    assert.match(
      String(r.stdout || ""),
      /\$env:TP_URL = 'http:\/\/operator-test\.example:18091'/
    )
    assert.doesNotMatch(String(r.stdout || ""), /100\.102\.12\.105/)
  })

  it("register-deliver-task fails closed without TP_URL before it writes the runner (error)", () => {
    const src = readFileSync(join(toolsDir, "register-deliver-task.ps1"), "utf8")
    const heres = [...src.matchAll(/@"[\s\S]*?"@|@'[\s\S]*?'@/g)]
    assert.ok(heres.length > 0, "runner here-string is missing")
    for (const here of heres) {
      assert.doesNotMatch(
        here[0],
        /TP_URL required/,
        "the generated runner must not throw; register time throws"
      )
    }
    const throwAt = src.search(/throw\s+"TP_URL required"/)
    const writeAt = src.search(/Set-Content/)
    assert.ok(throwAt >= 0, "missing TP_URL must throw")
    assert.ok(writeAt >= 0, "runner write is missing")
    assert.ok(throwAt < writeAt, "fail-closed must run before Set-Content")
    assert.match(src, /Get-TpEnv\s+"TP_URL"/)
  })

  it("the scan resolves a nested variable and flags a tools/ target (boundary)", () => {
    const sample = [
      '$root = "Z:\\Dad\\Coding\\TripPlanner"',
      '$script = Join-Path $root "tools\\run-deliver-notices.ps1"',
      "'@ | Set-Content -Path $script -Encoding ASCII",
    ].join("\n")
    const found = writeTargets(sample)
    assert.equal(found.length, 1)
    assert.match(found[0].resolved, /tools[\\/]/)

    const moved = [
      '$runRoot = Join-Path $env:ProgramData "TripPlanner"',
      '$script = Join-Path $runRoot "run-deliver-notices.ps1"',
      "'@ | Set-Content -Path $script -Encoding ASCII",
    ].join("\n")
    const clean = writeTargets(moved)
    assert.equal(clean.length, 1)
    assert.doesNotMatch(clean[0].resolved, /tools[\\/]/)
  })

  it("an unreadable write target is reported, not skipped (error)", () => {
    const found = writeTargets("Get-Date | Set-Content\n")
    assert.equal(found.length, 1)
    assert.equal(found[0].resolved, null)
  })
})
