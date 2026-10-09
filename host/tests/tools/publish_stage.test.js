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
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const stage = join(root, "app/tools/publish-stage.ps1")
const buildAndroid = join(root, "app/tools/build-android.ps1")
const publishRelease = join(root, "app/tools/publish-release.ps1")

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

describe("publish stage", () => {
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

  it("returns timeout when the share touch does not finish", () => {
    const lib = stage.replace(/'/g, "''")
    const r = runPs(
      ". '" + lib + "'\r\n" +
        "$action = { param($Share, $Joined) Start-Sleep -Seconds 30; 'copied' }\r\n" +
        "$got = Copy-ReleaseShare -Share 'C:\\missing' -Sources @('C:\\a.apk') -TimeoutSec 1 -Action $action\r\n" +
        "Write-Output $got\r\n"
    )
    assert.equal(r.status, 0, r.out)
    assert.match(r.out, /^timeout\s*$/m)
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
          "$ok = Copy-ReleaseShare -Share '" + share + "' -Sources @('" + file + "') -TimeoutSec 20\r\n" +
          "$miss = Copy-ReleaseShare -Share '" + missing + "' -Sources @('" + file + "') -TimeoutSec 20\r\n" +
          "Write-Output ('ok=' + $ok)\r\n" +
          "Write-Output ('miss=' + $miss)\r\n"
      )
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /ok=copied/)
      assert.match(r.out, /miss=absent/)
      assert.equal(readFileSync(join(dstDir, "TripPlanner-release.apk"), "utf8"), "apk")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("build-android opens the gradle apk path and does not recurse or slurp the library", () => {
    const text = readFileSync(buildAndroid, "utf8")
    assert.match(text, /build\\outputs\\apk\\release\\android-build-release-unsigned\.apk/)
    assert.match(text, /Find-StreamNeedles/)
    assert.match(text, /\$ProgressPreference = "SilentlyContinue"/)
    assert.doesNotMatch(text, /Get-ChildItem -LiteralPath \$androidBuild -Recurse -Filter \*\.apk/)
    assert.doesNotMatch(text, /Encoding\]::ASCII\.GetString/)
    assert.doesNotMatch(text, /Encoding\]::Unicode\.GetString/)
    assert.doesNotMatch(text, /Encoding\]::BigEndianUnicode\.GetString/)
  })

  it("the copy task runs when its script calls publish-copy and an old copier does not", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-copytask-"))
    const caller = join(dir, "tp-copy-0626.ps1")
    const oldCopy = join(dir, "old-copy.ps1")
    const missing = join(dir, "missing.ps1")
    writeFileSync(caller, "& 'D:\\projects\\TripPlanner\\app\\tools\\publish-copy.ps1'\n", "ascii")
    writeFileSync(oldCopy, "Copy-Item TripPlanner-0.6.28-arm64.apk\n", "ascii")
    const q = (p) => p.replace(/'/g, "''")
    const ps = [
      "$ErrorActionPreference = 'Stop'",
      ". '" + q(stage) + "'",
      "if (-not (Test-ScheduledCopyCommand -TaskToRun ('powershell.exe -File " + q(caller) + "'))) { throw 'caller should run' }",
      "if (Test-ScheduledCopyCommand -TaskToRun ('powershell.exe -File " + q(oldCopy) + "')) { throw 'old copier must not run' }",
      "if (Test-ScheduledCopyCommand -TaskToRun ('powershell.exe -File " + q(missing) + "')) { throw 'missing caller must not run' }",
      "if (-not (Test-ScheduledCopyCommand -TaskToRun 'powershell.exe -File D:\\app\\tools\\publish-copy.ps1')) { throw 'direct publish-copy should run' }",
      "Write-Output 'COPYTASK_OK'",
    ].join("\n")
    try {
      const r = runPs(ps)
      assert.equal(r.status, 0, r.out)
      assert.match(r.out, /COPYTASK_OK/)
      const release = readFileSync(publishRelease, "utf8")
      assert.match(release, /Test-ScheduledCopyCommand -TaskToRun \$taskLine\[0\]/)
      assert.doesNotMatch(release, /\$taskLine\[0\] -like "\*publish-copy\.ps1\*"/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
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
