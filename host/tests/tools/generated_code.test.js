/**
 * Gap C10: a registration script generated host/tools/run-deliver-notices.ps1 at
 * run time, so generated code landed in a source directory. Generated files
 * belong in a runtime directory.
 *
 * Scope: the PowerShell scripts under host/tools/. The pack-twin tools write
 * checked-in twins with an explicit --write flag and are a different subject.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readdirSync, readFileSync, statSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const toolsDir = join(root, "host/tools")
const repoToolsDir = join(root, "tools")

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

describe("no PowerShell script generates code into host/tools/ (gap C10)", () => {
  const scripts = [...psScripts(toolsDir), ...psScripts(repoToolsDir)]

  it("host/tools/ holds at least the known registration scripts (expected)", () => {
    const hostScripts = psScripts(toolsDir)
    assert.ok(hostScripts.length >= 5, "found " + hostScripts.length + " scripts")
    assert.ok(hostScripts.some((s) => s.endsWith("register-deliver-task.ps1")))
    assert.ok(hostScripts.some((s) => s.endsWith("register-artwork-worker.ps1")))
    assert.ok(hostScripts.some((s) => s.endsWith("register-caption-worker.ps1")))
  })

  it("every write cmdlet targets a path outside host/tools/ (expected)", () => {
    let checked = 0
    for (const file of scripts) {
      // verify-ui.ps1 lives in tools/ as the client gate. It writes cmd
      // wrappers to %TEMP% and also names Set-Content in a Get-Command pin
      // list, which this scan cannot tell from a write.
      if (file.replace(/\\/g, "/").endsWith("/tools/verify-ui.ps1")) continue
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
    assert.doesNotMatch(src, /host\\tools\\run-deliver-notices\.ps1/)
    assert.match(src, /run-deliver-notices\.ps1/)
  })

  it("the deliver host comes from the environment (expected)", () => {
    const src = readFileSync(join(toolsDir, "register-deliver-task.ps1"), "utf8")
    // The fallback keeps the shipped behavior unchanged.
    assert.match(src, /\$env:TP_URL/)
    assert.match(src, /http:\/\/100\.102\.12\.105:8091/)
    const line = src
      .split(/\r?\n/)
      .find((l) => /100\.102\.12\.105:8091/.test(l))
    assert.match(line, /TP_URL/, "the production host must be a fallback, not a literal set")
  })

  it("the scan resolves a nested variable and flags a host/tools/ target (boundary)", () => {
    const sample = [
      '$root = "Z:\\Dad\\Coding\\TripPlanner"',
      '$script = Join-Path $root "host\\tools\\run-deliver-notices.ps1"',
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
