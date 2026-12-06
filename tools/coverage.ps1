# Dot-sourced by tools/verify-ui.ps1. Runs in that script's scope.
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a
# UTF-8 em dash decodes to a curly quote that terminates a string early.
# Do not exit 0 from here: that would end the orchestrator on the success path.

# 7) Tests + line coverage in one run.
# OpenCppCoverage drives ctest with --cover_children, so the per-test environment
# that tests\CMakeLists.txt sets (offscreen platform, Qt bin on PATH) still applies
# and this gate keeps no second copy of it. ctest's exit code passes through the
# coverage tool, so a test failure and a coverage shortfall stay distinguishable.
if (-not (Test-Path $CTestExe)) { Write-Fail "missing ctest at $CTestExe" }
if ($CoverageExe -eq "") {
    # OpenCppCoverage: Dad desk has Program Files; GitHub windows-2022 has none.
    # Prefer param, known dirs, PATH, then chocolatey (runners ship choco and
    # are admin), then a silent NSIS install of the pinned 0.9.9.0 release.
    # Keeps the fix in tools/ so the gate works without workflow scope.
    $occCandidates = @(
        "C:\Program Files\OpenCppCoverage\OpenCppCoverage.exe",
        "C:\Users\kelby\Tools\OpenCppCoverage\OpenCppCoverage.exe",
        (Join-Path $RepoRoot "_work\tools\OpenCppCoverage\OpenCppCoverage.exe")
    )
    foreach ($cand in $occCandidates) {
        if ($cand -and (Test-Path -LiteralPath $cand)) { $CoverageExe = $cand; break }
    }
    if ($CoverageExe -eq "") {
        $cmdOcc = Get-Command OpenCppCoverage -ErrorAction SilentlyContinue
        if ($cmdOcc -and $cmdOcc.Source -and (Test-Path -LiteralPath $cmdOcc.Source)) {
            $CoverageExe = $cmdOcc.Source
        }
    }
    if ($CoverageExe -eq "" -or -not (Test-Path -LiteralPath $CoverageExe)) {
        $choco = Get-Command choco -ErrorAction SilentlyContinue
        if ($choco -and $choco.Source) {
            Write-Host "OpenCppCoverage: installing via chocolatey (opencppcoverage 0.9.9)"
            & $choco.Source install opencppcoverage --version 0.9.9 -y --no-progress
            if ($LASTEXITCODE -ne 0) {
                Write-Host ("NOTE choco install opencppcoverage exit " + $LASTEXITCODE)
            }
            foreach ($cand in $occCandidates) {
                if ($cand -and (Test-Path -LiteralPath $cand)) { $CoverageExe = $cand; break }
            }
            if ($CoverageExe -eq "") {
                $cmdOcc = Get-Command OpenCppCoverage -ErrorAction SilentlyContinue
                if ($cmdOcc -and $cmdOcc.Source -and (Test-Path -LiteralPath $cmdOcc.Source)) {
                    $CoverageExe = $cmdOcc.Source
                }
            }
        }
    }
    if ($CoverageExe -eq "" -or -not (Test-Path -LiteralPath $CoverageExe)) {
        $occUrl = "https://github.com/OpenCppCoverage/OpenCppCoverage/releases/download/release-0.9.9.0/OpenCppCoverageSetup-x64-0.9.9.0.exe"
        $occSetup = Join-Path $env:TEMP ("tp-occ-setup-" + [guid]::NewGuid().ToString("N").Substring(0, 8) + ".exe")
        $occDir = Join-Path $RepoRoot "_work\tools\OpenCppCoverage"
        Write-Host "OpenCppCoverage: downloading $occUrl"
        try {
            Invoke-WebRequest -Uri $occUrl -OutFile $occSetup -UseBasicParsing
            New-Item -ItemType Directory -Force -Path $occDir | Out-Null
            # Same silentArgs as the chocolatey package; /DIR pins a repo-local tree.
            $pOcc = Start-Process -FilePath $occSetup -ArgumentList @(
                "/VERYSILENT",
                "/SUPPRESSMSGBOXES",
                "/NORESTART",
                "/SP-",
                ("/DIR=" + $occDir)
            ) -Wait -PassThru
            if ($pOcc.ExitCode -ne 0) {
                Write-Host ("NOTE OpenCppCoverage NSIS exit " + $pOcc.ExitCode + "; trying default Program Files install")
                $pOcc2 = Start-Process -FilePath $occSetup -ArgumentList @(
                    "/VERYSILENT",
                    "/SUPPRESSMSGBOXES",
                    "/NORESTART",
                    "/SP-"
                ) -Wait -PassThru
                if ($pOcc2.ExitCode -ne 0) {
                    Write-Host ("NOTE OpenCppCoverage default NSIS exit " + $pOcc2.ExitCode)
                }
            }
        } catch {
            Write-Host ("NOTE OpenCppCoverage download/install: " + $_.Exception.Message)
        } finally {
            if (Test-Path -LiteralPath $occSetup) { Remove-Item -LiteralPath $occSetup -Force -ErrorAction SilentlyContinue }
        }
        foreach ($cand in @(
            (Join-Path $occDir "OpenCppCoverage.exe"),
            "C:\Program Files\OpenCppCoverage\OpenCppCoverage.exe"
        )) {
            if (Test-Path -LiteralPath $cand) { $CoverageExe = $cand; break }
        }
    }
}
if ($CoverageExe -eq "" -or -not (Test-Path -LiteralPath $CoverageExe)) {
    Write-Fail "missing OpenCppCoverage - install it or pass -CoverageExe"
}
if ($MinBranchCoverage -gt 0) {
    Write-Host "NOTE MSVC and OpenCppCoverage report no branch number; -MinBranchCoverage is ignored"
}

$covXml = Join-Path $env:TEMP ("tp-verify-ui-coverage-" + [guid]::NewGuid().ToString("N").Substring(0, 8) + ".xml")
$TempFiles += $covXml
$SrcDirs = @(
    (Join-Path $RepoRoot "kit"),
    (Join-Path $RepoRoot "client"),
    (Join-Path $RepoRoot "host"),
    (Join-Path $RepoRoot "features"),
    (Join-Path $RepoRoot "app")
)
$covArgs = @(
    "--quiet",
    "--cover_children"
)
foreach ($d in $SrcDirs) { $covArgs += @("--sources", $d) }
$covArgs += @(
    "--excluded_sources", $TestBuildDir,
    "--excluded_sources", (Join-Path $RepoRoot "_work"),
    "--excluded_sources", (Join-Path $ClientRoot "_work"),
    "--excluded_sources", (Join-Path $RepoRoot "app\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "kit\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "client\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "host\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "features\today\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "features\leave-by\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture-qt\QtMediaSource.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture-qt\JpegExif.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture-qt\CameraPermissions.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture-qt\QtScreenMedia.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OnnxFaceBackend.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OrtSession.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OrtRuntime.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture\blockhash.c"),
    "--excluded_sources", (Join-Path $RepoRoot "kit\vendor"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OcecEyeBackend.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OnnxScreenBackend.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "host\pb_hooks"),
    "--excluded_sources", (Join-Path $RepoRoot "host\pb_migrations"),
    "--excluded_sources", $QtPrefix,
    "--export_type", "cobertura:$covXml",
    "--", $CTestExe, "--test-dir", $TestBuildDir, "--output-on-failure"
)
# A failing ctest writes to stderr. Under "Stop" that would raise NativeCommandError
# and kill the script before it can name the reason, which is why this runs inside
# Invoke-Native like every other native call.
# ToString() keeps stderr lines as plain text; otherwise they print as error records.
$ctestText = ((Invoke-Native {
    & $CoverageExe $covArgs 2>&1 | ForEach-Object { $_.ToString() }
}) -join "`r`n")
$ctestExit = $LASTEXITCODE
Write-Host $ctestText

# Fail closed: require a parseable ctest summary. Never assume the suite ran.
$testsTotal = $null
$testsFailed = $null
if ($ctestText -match '(?m)^\s*\d+% tests passed,\s*(\d+) tests failed out of\s*(\d+)') {
    $testsFailed = [int]$Matches[1]
    $testsTotal = [int]$Matches[2]
}
if ($null -eq $testsTotal) {
    Write-Fail "could not parse the ctest summary (fail closed) - exit $ctestExit"
}
if ($testsTotal -lt 1) { Write-Fail "ctest ran zero tests" }
if ($testsFailed -ne 0) {
    $failedTests = @()
    foreach ($row in ($ctestText -split "`r?`n")) {
        if ($row -match '^\s*\d+\s*-\s*(\S+)\s*\(') { $failedTests += $Matches[1] }
    }
    $why = ""
    if ($failedTests.Count -gt 0) { $why = " - " + ($failedTests -join ", ") }
    Write-Fail ("tests failed: {0}/{1} passed, {2} failed (ctest exit {3}){4}" -f `
        ($testsTotal - $testsFailed), $testsTotal, $testsFailed, $ctestExit, $why)
}
if ($ctestExit -ne 0) {
    # Every test passed, so the nonzero code came from the run itself, not from a test.
    Write-Fail "test run exited $ctestExit while every test passed (fail closed)"
}
Write-Host ("PASS tests {0}/{0}" -f $testsTotal)

# 8) Line coverage floor.
# The report holds one package per test executable, so the same source file appears
# once per executable. The document-level line-rate therefore counts every file four
# times and understates the truth. Union the per-line hits by file instead.
if (-not (Test-Path $covXml)) { Write-Fail "coverage report was not written (fail closed)" }
$covered = @{}
$known = @{}
try {
    $xml = New-Object System.Xml.XmlDocument
    $xml.Load($covXml)
    foreach ($cls in $xml.SelectNodes("//class")) {
        $file = $cls.GetAttribute("filename")
        if (-not $file) { continue }
        $key = $file.ToLower()
        if (-not $known.ContainsKey($key)) {
            $known[$key] = New-Object 'System.Collections.Generic.HashSet[int]'
            $covered[$key] = New-Object 'System.Collections.Generic.HashSet[int]'
        }
        foreach ($ln in $cls.SelectNodes("lines/line")) {
            $n = [int]$ln.GetAttribute("number")
            [void]$known[$key].Add($n)
            if ([int]$ln.GetAttribute("hits") -gt 0) { [void]$covered[$key].Add($n) }
        }
    }
} catch {
    Write-Fail ("could not read the coverage report (fail closed): " + $_.Exception.Message)
}
if ($known.Keys.Count -lt 1) { Write-Fail "coverage report named no source file (fail closed)" }

# A source file the tests never load reports nothing at all. Treat that silence as
# zero, not as an absent row, or a wholly untested file would raise the average.
# main.cpp defines main(), and AppServices.cpp is the body it calls, so no
# test binary can link either.
# FaceProbe.cpp is the device-only arm64 probe; no ctest binary can link it.
# QtMediaSource.cpp is the Multimedia wrapper; hardware lines are not a ctest path.
# JpegExif.cpp and CameraPermissions.cpp are the same class of file: the JPEG
# writer and the Android consent calls are not a ctest path.
# QtScreenMedia.cpp is the Brief 19 clip decoder, the same class of file: a real
# decode needs a real video file and a decoder on the machine, and neither is a
# ctest path. What CAN be executed is executed - client/tests/tst_qt_capture_sources.cpp
# runs the shipped arm offscreen (a file that is not a video decodes to no
# frames, which holds the clip back) and pins the shape of the file, including
# that it never plays, never pumps the caller's event loop and bounds every
# wait. Everything that decides anything lives in VideoSampler.cpp and
# ScreeningService.cpp, which ARE measured.
# OnnxFaceBackend.cpp is the ONNX wrapper; ctest never loads yunet/sface.
# OrtSession.cpp is the shared ORT bootstrap; ctest never loads models.
# OrtRuntime.cpp is the process-wide Ort::Env owner on top of OrtSession; the
# same class of file - ctest never loads ONNX weights, so its initialize and
# session arms are not a measurable path.
# blockhash.c is vendored MIT C; malloc-fail arms are not a ctest path.
# kit/vendor/ is vendored from kvp-shared. Its coverage is the kvp-shared gate's
# (core-kernel and store both have their own ctest targets there);
# host/tools/sync-vendored.mjs proves every copy here is the text that gate
# measured, byte for byte.
# OcecEyeBackend.cpp is the ONNX wrapper; ctest never loads ocec.onnx.
# OnnxScreenBackend.cpp is the ONNX wrapper for Brief 19 screening; ctest never
# loads clip_vision_int8.onnx, which is not even in git. Everything it would
# otherwise decide lives in ScreenPrompts.cpp and ScreenImagePrep.cpp, which
# ARE measured, and app/tests/tst_models.cpp fails if a decision moves in here.
# WinFolderDialog.cpp is the Windows-only native folder dialog; no ctest
# binary can show a native IFileOpenDialog.
# AndroidDriveAuthorizer.cpp is the Android-only Drive consent path; no ctest
# binary can run the Play Services intent pump.
$missing = @()
$rootPrefix = $RepoRoot.ToLower()
foreach ($d in $SrcDirs) {
    Get-ChildItem -Path $d -Recurse -Include *.cpp -ErrorAction SilentlyContinue | ForEach-Object {
        if ($_.Name -ieq "main.cpp") { return }
        if ($_.Name -ieq "AppServices.cpp") { return }
        if ($_.Name -ieq "FaceProbe.cpp") { return }
        if ($_.Name -ieq "QtMediaSource.cpp") { return }
        if ($_.Name -ieq "JpegExif.cpp") { return }
        if ($_.Name -ieq "CameraPermissions.cpp") { return }
        if ($_.Name -ieq "QtScreenMedia.cpp") { return }
        if ($_.Name -ieq "OnnxFaceBackend.cpp") { return }
        if ($_.Name -ieq "OrtSession.cpp") { return }
        if ($_.Name -ieq "OrtRuntime.cpp") { return }
        if ($_.Name -ieq "OcecEyeBackend.cpp") { return }
        if ($_.Name -ieq "OnnxScreenBackend.cpp") { return }
        if ($_.Name -ieq "WinFolderDialog.cpp") { return }
        if ($_.Name -ieq "AndroidDriveAuthorizer.cpp") { return }
        if ($_.FullName -match '[\\/]vendor[\\/]') { return }
        if ($_.FullName -match '[\\/]tests[\\/]') { return }
        if ($_.FullName -match '[\\/]pb_hooks[\\/]') { return }
        if ($_.FullName -match '[\\/]_work[\\/]') { return }
        if ($_.FullName -match '[\\/]CMakeFiles[\\/]') { return }
        $rel = $_.FullName.ToLower()
        if ($rel.StartsWith($rootPrefix)) { $rel = $rel.Substring($rootPrefix.Length).TrimStart("\") }
        $found = $false
        foreach ($k in $known.Keys) { if ($k.EndsWith($rel)) { $found = $true; break } }
        if (-not $found) { $missing += $_.FullName }
    }
}
if ($missing.Count -gt 0) {
    Write-Host "Source files with no coverage data at all:"
    foreach ($m in $missing) { Write-Host ("  " + $m) }
    Write-Fail ("{0} source file(s) were never loaded by a test (fail closed)" -f $missing.Count)
}

$totalLines = 0
$totalHit = 0
foreach ($k in $known.Keys) {
    $totalLines += $known[$k].Count
    $totalHit += $covered[$k].Count
}
if ($totalLines -lt 1) { Write-Fail "coverage report held zero measurable lines (fail closed)" }
# Truncate, never round up: 98.999 must not print as 99.00.
$lineCov = [math]::Truncate(($totalHit / $totalLines) * 10000) / 100

if ($lineCov -lt $MinLineCoverage) {
    $offenders = @()
    foreach ($k in ($known.Keys | Sort-Object)) {
        $t = $known[$k].Count
        if ($t -lt 1) { continue }
        $r = [math]::Truncate(($covered[$k].Count / $t) * 10000) / 100
        if ($r -lt $MinLineCoverage) {
            $offenders += ("{0} line {1} ({2}/{3})" -f $k, $r, $covered[$k].Count, $t)
        }
    }
    Write-Host "Files under the coverage floor:"
    foreach ($o in $offenders) { Write-Host ("  " + $o) }
    Write-Fail ("coverage below floor: line {0}/{1} (branch not measured on MSVC)" -f $lineCov, $MinLineCoverage)
}

