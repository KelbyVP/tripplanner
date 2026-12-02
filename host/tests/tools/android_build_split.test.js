/**
 * build-android.ps1 is the orchestrator. The stage bodies live in
 * android-toolchain.ps1, android-package.ps1, android-sign.ps1, and
 * android-install.ps1. Order-sensitive pins read the dot-sources in place.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync } from "node:fs"
import { dirname, join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const tools = join(root, "app/tools")

function expandPs1(path, depth = 0) {
  if (depth > 8) return ""
  const raw = readFileSync(path, "utf8")
  const dir = dirname(path)
  const lines = raw.split(/\r?\n/)
  const out = []
  for (const line of lines) {
    const m = line.match(/^\.\s+\(Join-Path\s+\$PSScriptRoot\s+"([^"]+)"\)\s*$/)
    out.push(line)
    if (m) {
      const nested = expandPs1(join(dir, m[1].replace(/\\/g, "/")), depth + 1).replace(/\s+$/, "")
      if (nested) out.push(nested)
    }
  }
  return out.join("\n")
}

const script = expandPs1(join(tools, "build-android.ps1"))
const split = script.indexOf("TP_ANDROID_SERIAL")
const stage1 = split < 0 ? script : script.slice(0, split)
const stage2 = split < 0 ? "" : script.slice(split)

describe("android build split", () => {
  it("keeps one Write-Fail and routes both stages through it", () => {
    const defs = script.match(/function Write-Fail\b/g) || []
    assert.equal(defs.length, 1)
    assert.equal(script.includes("Write-Fail2"), false)
    assert.match(script, /FAIL  stage \{0\}/)
    assert.match(script, /\$global:FailStage = "1"/)
    assert.match(script, /\$global:FailStage = "2"/)
  })

  it("keeps stage 1 free of adb", () => {
    assert.ok(split >= 0)
    for (const banned of ["adb.exe", " adb ", "\nadb ", "--install", "--reinstall", "--device"]) {
      assert.equal(stage1.includes(banned), false, banned)
    }
  })

  it("signs before the device copy", () => {
    const signAt = stage2.toLowerCase().indexOf("apksigner")
    const installAt = stage2.indexOf("install")
    assert.ok(signAt >= 0)
    assert.ok(installAt > signAt)
    assert.match(script, /zipalign -f -P 16/)
    assert.match(script, /Invoke-Step -Name "apksigner sign"/)
    assert.match(script, /Invoke-Step -Name "apksigner verify"/)
    assert.match(script, /Invoke-Step -Name "keytool"/)
  })

  it("installs the signed package", () => {
    let saw = false
    for (const line of stage2.split("\n")) {
      if (!line.includes("install")) continue
      const trimmed = line.trim()
      if (trimmed.startsWith("#")) continue
      if (trimmed.includes("Write-Host") || trimmed.includes("Write-Fail")) continue
      saw = true
      assert.equal(line.includes("unsigned"), false, line)
      assert.equal(line.includes("$pkg.FullName"), false, line)
    }
    assert.equal(saw, true)
    const startAt = stage2.indexOf("start-server")
    const getpropAt = stage2.indexOf("getprop")
    assert.ok(startAt >= 0 && startAt < getpropAt)
    assert.match(stage2, /arm64-v8a/)
    assert.match(stage2, /x86_64/)
    assert.match(stage2, /"x86"/)
    assert.match(stage2, /armeabi-v7a/)
    assert.match(stage2, /\^\\d\+\$/)
    assert.match(stage2, /yunet faces 1\(\?!\\d\)/)
    assert.match(stage2, /sface dim 128\(\?!\\d\)/)
    assert.match(stage2, /PASS  stage 2/)
  })

  it("resolves headers before cmake configure and keeps the package checks", () => {
    const ensureAt = script.indexOf("onnxruntime_cxx_api.h")
    const cmakeAt = script.indexOf("cmake configure")
    assert.ok(ensureAt >= 0 && ensureAt < cmakeAt)
    assert.match(script, /TP_ORT_INCLUDE/)
    assert.match(script, /-PtpOnnxRuntimeVersion/)
    assert.match(script, /androiddeployqt/)
    assert.match(script, /libonnxruntime\.so/)
    assert.match(script, /yunet\.onnx/)
    assert.match(script, /sface\.onnx/)
    assert.match(script, /ocec\.onnx/)
    assert.match(script, /PASS  stage 1/)
    assert.match(script, /publish-stage\.ps1/)
    assert.match(script, /Find-StreamNeedles/)
    assert.match(script, /utf16le/)
    assert.match(script, /utf16be/)
    assert.match(script, /libTripPlannerApp/)
    assert.match(script, /native libraries are compressed/)
    assert.match(script, /Qt6QuickControls2Basic_arm64-v8a/)
    assert.match(script, /Qt6Test_arm64-v8a/)
    assert.equal(script.includes("1.20.1"), false)
    assert.equal(script.includes("1.21.0"), false)
    const needle = "android-*-deployment-settings.json"
    const json = script.indexOf(needle)
    const start = script.lastIndexOf("Get-ChildItem", json)
    assert.ok(json >= 0 && start >= 0)
    const window = script.slice(start, json + needle.length + 400)
    assert.match(window, /-Recurse/)
    assert.match(script.slice(start, script.indexOf("android deployment settings json missing")), /TripPlannerApp/)
    const jsonFail = script.indexOf("android deployment settings json missing")
    const outputAt = script.indexOf("--output", jsonFail)
    const between = script.slice(jsonFail, outputAt)
    assert.match(between, /DirectoryName/)
    assert.equal(between.includes('Join-Path $BuildDir "android-build"'), false)
    assert.match(script, /build\\outputs\\apk\\release\\android-build-release-unsigned\.apk/)
    assert.equal(/Get-ChildItem -LiteralPath \$androidBuild -Recurse -Filter \*\.apk/.test(script), false)
  })

  it("shares signing and reads the version code from CMake", () => {
    for (const name of ["build-android.ps1", "publish-release.ps1", "publish-copy.ps1"]) {
      const text = readFileSync(join(tools, name), "utf8")
      assert.match(text, /android-sign\.ps1/, name)
    }
    const publish = readFileSync(join(tools, "publish-release.ps1"), "utf8")
    assert.match(publish, /Get-VersionCode/)
    const formula = readFileSync(join(tools, "version-code.ps1"), "utf8")
    const cmake = readFileSync(join(root, "CMakeLists.txt"), "utf8")
    assert.match(formula, /TP_VERSION_CODE/)
    const quoted = formula.match(/\$pattern = '([^']+)'/)
    assert.ok(quoted)
    const parsed = cmake.match(new RegExp(quoted[1]))
    assert.ok(parsed, "version-code.ps1 pattern does not match CMakeLists.txt")
    assert.equal(parsed[1], "10000")
    assert.equal(parsed[2], "100")
    const stage = readFileSync(join(tools, "publish-stage.ps1"), "utf8")
    assert.match(stage, /apk-audit\.ps1/)
    assert.match(stage, /release-share\.ps1/)
    assert.match(readFileSync(join(tools, "apk-audit.ps1"), "utf8"), /function Find-StreamNeedles/)
    const share = readFileSync(join(tools, "release-share.ps1"), "utf8")
    assert.match(share, /function Write-Utf8NoBom/)
    assert.match(share, /function Copy-ReleaseShare/)
    assert.doesNotMatch(share, /TimeoutSec/)
  })

  it("stays ASCII", () => {
    const names = readdirSync(tools).filter((name) => name.endsWith(".ps1"))
    for (const name of names) {
      const bytes = readFileSync(join(tools, name))
      for (const b of bytes) assert.ok(b < 128, name)
    }
    for (const b of Buffer.from(script, "utf8")) assert.ok(b < 128)
  })
})
