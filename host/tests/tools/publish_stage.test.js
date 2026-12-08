/**
 * The Android publish script must not block after the package exists.
 *
 * build-android.ps1 used to recurse the gradle tree for any apk, then copy
 * libTripPlannerApp.so into three full strings. On the 0.6.31 publish that
 * recurse never returned: the package was already on disk, the powershell
 * process sat at the same CPU, and signing had not started. publish-release
 * then calls Test-Path on the updates share, which hangs or throws from the
 * session that built the apk, and Set-Content -Encoding utf8 writes a BOM
 * that the phone's JSON parser rejects.
 *
 * These checks run the share and byte-scan helpers, and they read the two
 * scripts so the recurse and the BOM write cannot come back.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const stage = join(root, "app/tools/publish-stage.ps1")
const buildAndroid = join(root, "app/tools/build-android.ps1")
const publishRelease = join(root, "app/tools/publish-release.ps1")

function expandPs1(path, depth = 0) {
  if (depth > 8) return ""
  const raw = readFileSync(path, "utf8")
  const dir = dirname(path)
  const lines = raw.split(/\r?\n/)
  const out = []
  for (const line of lines) {
    const m = line.match(/^\.\s+\(Join-Path\s+\$PSScriptRoot\s+"([^"]+)"\)\s*$/)
    out.push(line)
    if (m) out.push(expandPs1(join(dir, m[1].replace(/\\/g, "/")), depth + 1).replace(/\s+$/, ""))
  }
  return out.join("\n")
}

function runPs(scriptText) {
  const dir = mkdtempSync(join(tmpdir(), "tp-pubstage-"))
  const file = join(dir, "driver.ps1")
  try {
    writeFileSync(file, scriptText, "ascii")
    const r = spawnSync(
      "powershell.exe",
      ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", file],
      { encoding: "utf8" }
    )
    return { status: r.status, out: (r.stdout || "") + (r.stderr || "") }
  } finally {
    rmSync(dir, { recursive: true, force: true })
  }
}

function bytesOf(text, encoding) {
  const out = []
  for (let i = 0; i < text.length; i++) {
    const c = text.charCodeAt(i)
    if (encoding === "ascii") out.push(c)
    else if (encoding === "utf16le") out.push(c, 0)
    else out.push(0, c)
  }
  return Buffer.from(out)
}

describe("publish stage", { skip: process.platform !== "win32" }, () => {
  it("finds a needle that crosses a chunk, in each encoding, and leaves a missing one false", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-needles-"))
    const bin = join(dir, "hay.bin")
    try {
      const parts = [
        Buffer.from([1, 2, 3, 4]),
        bytesOf("yunet.onnx", "ascii"),
        Buffer.from([9, 9]),
        bytesOf("sface.onnx", "utf16le"),
        Buffer.from([8]),
        bytesOf("ocec.onnx", "utf16be"),
      ]
      writeFileSync(bin, Buffer.concat(parts))
      const lib = stage.replace(/'/g, "''")
      const hay = bin.replace(/'/g, "''")
      const r2 = runPs(
        ". '" + lib + "'\r\n" +
          "$fs = [System.IO.File]::OpenRead('" + hay + "')\r\n" +
          "try {\r\n" +
          "  $found = Find-StreamNeedles -Stream $fs -ChunkSize 8 -Specs @(\r\n" +
          "    @{ Name = 'yunet.onnx'; Encodings = @('ascii','utf16le','utf16be') },\r\n" +
          "    @{ Name = 'sface.onnx'; Encodings = @('ascii','utf16le','utf16be') },\r\n" +
          "    @{ Name = 'ocec.onnx'; Encodings = @('ascii','utf16le','utf16be') },\r\n" +
          "    @{ Name = 'clip_vision_int8.onnx'; Encodings = @('utf16le') },\r\n" +
          "    @{ Name = 'missing.onnx'; Encodings = @('ascii') }\r\n" +
          "  )\r\n" +
          "  foreach ($k in @('yunet.onnx','sface.onnx','ocec.onnx','clip_vision_int8.onnx','missing.onnx')) {\r\n" +
          "    Write-Output ($k + '=' + $found[$k])\r\n" +
          "  }\r\n" +
          "} finally { $fs.Dispose() }\r\n"
      )
      assert.equal(r2.status, 0, r2.out)
      assert.match(r2.out, /yunet\.onnx=True/)
      assert.match(r2.out, /sface\.onnx=True/)
      assert.match(r2.out, /ocec\.onnx=True/)
      assert.match(r2.out, /clip_vision_int8\.onnx=False/)
      assert.match(r2.out, /missing\.onnx=False/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("does not treat an ASCII clip filename as the embedded weight", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-clip-"))
    const bin = join(dir, "hay.bin")
    try {
      writeFileSync(bin, Buffer.concat([
        Buffer.from("clip_vision_int8.onnx", "ascii"),
        bytesOf("yunet.onnx", "utf16le"),
      ]))
      const lib = stage.replace(/'/g, "''")
      const hay = bin.replace(/'/g, "''")
      const r = runPs(
        ". '" + lib + "'\r\n" +
          "$fs = [System.IO.File]::OpenRead('" + hay + "')\r\n" +
          "try {\r\n" +
          "  $found = Find-StreamNeedles -Stream $fs -ChunkSize 64 -Specs @(\r\n" +
          "    @{ Name = 'clip_vision_int8.onnx'; Encodings = @('utf16le') },\r\n" +
          "    @{ Name = 'yunet.onnx'; Encodings = @('utf16le') }\r\n" +
          "  )\r\n" +
          "  Write-Output ('clip=' + $found['clip_vision_int8.onnx'])\r\n" +
          "  Write-Output ('yunet=' + $found['yunet.onnx'])\r\n" +
          "} finally { $fs.Dispose() }\r\n"
      )
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /clip=False/)
      assert.match(r.out, /yunet=True/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("writes latest.json with no BOM", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-bom-"))
    const json = join(dir, "latest.json")
    try {
      const lib = stage.replace(/'/g, "''")
      const dest = json.replace(/'/g, "''")
      const r = runPs(
        ". '" + lib + "'\r\n" +
          "Write-Utf8NoBom -Path '" + dest + "' -Text '{ok:1}'\r\n"
      )
      assert.equal(r.status, 0, r.out)
      const raw = readFileSync(json)
      assert.equal(raw[0], 123)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("reports stalled when the share call makes no progress, so the fallback can run", () => {
    const lib = stage.replace(/'/g, "''")
    const r = runPs(
      ". '" + lib + "'\r\n" +
        "$action = { param($Share, $Joined, $Progress) Start-Sleep -Seconds 600; 'copied' }\r\n" +
        "$got = Copy-ReleaseShare -Share 'C:\\missing' -Sources @('C:\\a.apk') -StallSec 3 -Action $action\r\n" +
        "Write-Output $got\r\n"
    )
    assert.equal(r.status, 0, r.out)
    assert.match(r.out, /^stalled\s*$/m)
  })

  it("copies staged files into a local folder and reports a missing folder", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-share-"))
    const srcDir = join(dir, "src")
    const dstDir = join(dir, "dst")
    try {
      mkdirSync(srcDir)
      mkdirSync(dstDir)
      const apk = join(srcDir, "TripPlanner-release.apk")
      writeFileSync(apk, "apk")
      const lib = stage.replace(/'/g, "''")
      const share = dstDir.replace(/'/g, "''")
      const file = apk.replace(/'/g, "''")
      const missing = join(dir, "nope").replace(/'/g, "''")
      const r = runPs(
        ". '" + lib + "'\r\n" +
          "$ok = Copy-ReleaseShare -Share '" + share + "' -Sources @('" + file + "')\r\n" +
          "$miss = Copy-ReleaseShare -Share '" + missing + "' -Sources @('" + file + "')\r\n" +
          "Write-Output ('ok=' + $ok)\r\n" +
          "Write-Output ('miss=' + $miss)\r\n"
      )
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /ok=copied/)
      assert.match(r.out, /miss=absent/)
      assert.equal(readFileSync(join(dstDir, "TripPlanner-release.apk"), "utf8"), "apk")
      assert.deepEqual(readdirSync(dstDir), ["TripPlanner-release.apk"], "a .partial file was left on the share")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("removes its own .partial file when the copy stalls or is denied", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-share-partial-"))
    const srcDir = join(dir, "src")
    const dstDir = join(dir, "dst")
    try {
      mkdirSync(srcDir)
      mkdirSync(dstDir)
      const apk = join(srcDir, "TripPlanner-release.apk")
      writeFileSync(apk, "apk")
      const lib = stage.replace(/'/g, "''")
      const share = dstDir.replace(/'/g, "''")
      const file = apk.replace(/'/g, "''")
      const r = runPs(
        ". '" + lib + "'\r\n" +
          "$share = '" + share + "'\r\n" +
          "$file = '" + file + "'\r\n" +
          "$stall = {\r\n" +
          "  param($Share, $Joined, $Progress)\r\n" +
          "  $part = (Join-Path $Share 'TripPlanner-release.apk') + '.partial'\r\n" +
          "  [System.IO.File]::WriteAllText($part, 'half')\r\n" +
          "  [System.IO.File]::WriteAllText($Progress, 'start')\r\n" +
          "  Start-Sleep -Seconds 600\r\n" +
          "  'copied'\r\n" +
          "}\r\n" +
          "$deny = {\r\n" +
          "  param($Share, $Joined, $Progress)\r\n" +
          "  $part = (Join-Path $Share 'TripPlanner-release.apk') + '.partial'\r\n" +
          "  [System.IO.File]::WriteAllText($part, 'half')\r\n" +
          "  throw 'access denied'\r\n" +
          "}\r\n" +
          "Write-Output ('stalled=' + (Copy-ReleaseShare -Share $share -Sources @($file) -StallSec 3 -Action $stall))\r\n" +
          "Write-Output ('denied=' + (Copy-ReleaseShare -Share $share -Sources @($file) -StallSec 4 -Action $deny))\r\n" +
          "Write-Output ('left=' + ((Get-ChildItem -LiteralPath $share -Force | ForEach-Object Name) -join ','))\r\n"
      )
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /stalled=stalled/)
      assert.match(r.out, /denied=denied/)
      assert.match(r.out, /left=\s*$/m)
      assert.deepEqual(readdirSync(dstDir), [], "a .partial file was left on the share")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("build-android opens the gradle apk path and does not recurse or slurp the library", () => {
    const text = expandPs1(buildAndroid)
    assert.match(text, /build\\outputs\\apk\\release\\android-build-release-unsigned\.apk/)
    assert.match(text, /Find-StreamNeedles/)
    assert.match(text, /\$ProgressPreference = "SilentlyContinue"/)
    assert.doesNotMatch(text, /Get-ChildItem -LiteralPath \$androidBuild -Recurse -Filter \*\.apk/)
    assert.doesNotMatch(text, /Encoding\]::ASCII\.GetString/)
    assert.doesNotMatch(text, /Encoding\]::Unicode\.GetString/)
    assert.doesNotMatch(text, /Encoding\]::BigEndianUnicode\.GetString/)
  })

  it("publish-release writes a BOM-free manifest and cannot block on the share", () => {
    const text = readFileSync(publishRelease, "utf8")
    assert.match(text, /Write-Utf8NoBom/)
    assert.match(text, /Copy-ReleaseShare/)
    assert.match(text, /\$ProgressPreference = "SilentlyContinue"/)
    assert.doesNotMatch(text, /Set-Content[^\n]*-Encoding utf8/)
    assert.doesNotMatch(text, /if \(Test-Path -LiteralPath \$ServerShare\)/)
  })
})
