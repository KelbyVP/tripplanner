/**
 * Keel checks and the server gate stages are named functions.
 *
 * tools/keel-check.ps1 and tools/verify.ps1 had grown into one straight-line
 * script each. The checks are functions now. verify.ps1 stays ASCII, and
 * Write-Fail throws so the one finally block is the PocketBase cleanup.
 *
 * Read-only. It parses the scripts rather than running them.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const keel = readFileSync(join(root, "tools/keel-check.ps1"), "utf8")
const verify = readFileSync(join(root, "tools/verify.ps1"), "utf8")

const keelChecks = [
  "Initialize-KeelRepoRoot",
  "Read-KeelGate",
  "Test-KeelUniqueHomes",
  "Test-KeelWorkflow",
  "Test-KeelFeatures",
  "Test-KeelRootCmake",
  "Test-KeelProductLock",
  "Test-KeelLeftovers",
  "Test-KeelImportDag",
]

const verifyStages = [
  "Invoke-VerifyNpm",
  "Invoke-EscapePartyDryRun",
  "Invoke-PackTwinChecks",
  "Invoke-DuplicationGate",
  "Invoke-ServerTests",
  "Invoke-CoverageFloor",
  "Invoke-PackingCoverage",
  "Invoke-CollectionRules",
]

function nonAscii(src) {
  const bad = []
  src.split(/\r?\n/).forEach((line, i) => {
    if (/[^\x00-\x7F]/.test(line)) bad.push(i + 1 + ": " + line)
  })
  return bad
}

function between(src, startName, endName) {
  const start = src.indexOf("function " + startName)
  const end = src.indexOf("function " + endName)
  assert.ok(start >= 0, "missing function " + startName)
  assert.ok(end > start, startName + " does not precede " + endName)
  return src.slice(start, end)
}

describe("keel checks are named functions", () => {
  it("defines each check and dot-sources it (expected)", () => {
    for (const name of keelChecks) {
      assert.match(keel, new RegExp("^function " + name + "\\b", "m"), name)
      assert.match(keel, new RegExp("^\\. " + name + "\\s*$", "m"), "call " + name)
    }
  })

  it("sends both string-list tests through Get-KeelMapStringList (expected)", () => {
    const jsonFn = between(keel, "Test-JsonStringArray", "Test-KeelJsonObject")
    const listFn = between(keel, "Test-StringList", "Test-KeelMatch")
    assert.match(jsonFn, /Get-KeelMapStringList/)
    assert.match(listFn, /Get-KeelMapStringList/)
    assert.match(keel, /Test-JsonStringArray \$gate\.unique_homes/)
    assert.match(keel, /Get-KeelMapStringList \$map\.gone "gone" \$true/)
    assert.match(keel, /Get-KeelMapStringList \$map\.allow "allow" \$false/)
    assert.match(
      keel,
      /docs\/keel-leftover-map\.json \$Kind must be a JSON array of repo-relative strings/
    )
  })

  it("stays ASCII (boundary)", () => {
    const bad = nonAscii(keel)
    assert.deepEqual(bad, [], "non-ASCII in tools/keel-check.ps1:\n" + bad.join("\n"))
  })
})

describe("verify stages are named functions", () => {
  it("defines each stage and dot-sources it (expected)", () => {
    for (const name of verifyStages) {
      assert.match(verify, new RegExp("^function " + name + "\\b", "m"), name)
      assert.match(verify, new RegExp("^\\s*\\. " + name + "\\s*$", "m"), "call " + name)
    }
  })

  it("throws from Write-Fail into the one PocketBase finally (expected)", () => {
    const fn = between(verify, "Write-Fail", "Ensure-Dir")
    assert.match(fn, /\bthrow\b/)
    assert.doesNotMatch(fn, /\bexit\b/)
    assert.match(verify, /\$script:VerifyFailed/)
    const finals = verify.match(/\}\s*finally\s*\{/g) || []
    assert.equal(finals.length, 1, "expected one finally, found " + finals.length)
    const stops = verify.match(/Stop-Process/g) || []
    assert.equal(stops.length, 1, "expected one Stop-Process, found " + stops.length)
    assert.ok(
      verify.indexOf("Stop-Process") > verify.search(/\}\s*finally\s*\{/),
      "Stop-Process is outside the finally block"
    )
  })

  it("keeps the coverage floors and the jscpd paths (boundary)", () => {
    assert.match(verify, /\[double\]\$MinLineCoverage\s*=\s*99\b/)
    assert.match(verify, /\[double\]\$MinBranchCoverage\s*=\s*94\b/)
    assert.match(verify, /\$jscpdPaths\s*=\s*@\("host\/pb_hooks", "host\/tools"\)/)
  })

  it("stays ASCII (boundary)", () => {
    const bad = nonAscii(verify)
    assert.deepEqual(bad, [], "non-ASCII in tools/verify.ps1:\n" + bad.join("\n"))
  })
})
