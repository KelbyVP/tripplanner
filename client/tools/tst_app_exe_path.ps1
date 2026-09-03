# Unit test for app-exe-path.ps1. Run by verify-ui.ps1 step 1c.
#
# ASCII ONLY. Same reason as verify-ui.ps1: Windows PowerShell 5.1 reads a
# BOM-less file as ANSI.
#
# The defect this pins down: three scripts resolved TripPlannerApp.exe from
# their own idea of the build tree, and one of them was wrong. verify-ui.ps1
# builds into the REPO ROOT _work/build (CLAUDE.md: configure from the repo
# root, cmake -S ., not -S client), but repair-start-menu-shortcut.ps1 looked
# only in client/_work/build. On this machine that path held a 2026-08-26
# binary predating Ports, Pack, Memories and Brief 19 entirely, so every gate
# run printed "PASS start-menu-shortcut" after running check-qt-runtime.ps1
# against that stale exe and pointing the Start Menu tile at it. The gate said
# it had validated the build it had just produced; it had not touched it.
#
# capture-look-lock.ps1 had already been fixed for exactly this, in its own
# copy. Nothing carried the fix to the third copy, because there was no one
# place for it to live. That missing seam is the root cause, so the fix is the
# seam - one resolver - not a second patched copy.
$ErrorActionPreference = "Stop"

$script:Failures = @()
function Assert-Equal([string]$name, $expected, $actual) {
    if ([string]$expected -ne [string]$actual) {
        $script:Failures += ("{0}`n    expected: {1}`n    actual:   {2}" -f $name, $expected, $actual)
    }
}
function Assert-True([string]$name, $actual) {
    if (-not $actual) { $script:Failures += ("{0}`n    expected true, got false" -f $name) }
}

$ClientTools = $PSScriptRoot
$ClientRoot = Split-Path -Parent $ClientTools
$RepoRoot = Split-Path -Parent $ClientRoot

$resolver = Join-Path $ClientTools "app-exe-path.ps1"
if (-not (Test-Path $resolver)) {
    Write-Host "FAIL app-exe-path"
    Write-Host "  missing $resolver - the one home for resolving TripPlannerApp.exe"
    exit 1
}
. $resolver

# A throwaway tree, so the assertions are about the resolution order and not
# about whatever this machine happens to have built.
$sandbox = Join-Path $env:TEMP ("tp-app-exe-" + [guid]::NewGuid().ToString("N").Substring(0, 8))
function New-FakeExe([string]$Dir) {
    New-Item -ItemType Directory -Force -Path $Dir | Out-Null
    Set-Content -Path (Join-Path $Dir "TripPlannerApp.exe") -Value "fake" -Encoding ASCII
}

try {
    $rootBuild = Join-Path $sandbox "_work\build"
    $clientBuild = Join-Path $sandbox "client\_work\build"

    # 1) The bug itself. Both trees hold an exe; the repo-root one is the one
    #    the gate just built, so it wins. Reversed, the gate validates and pins
    #    a binary it did not produce.
    New-FakeExe $rootBuild
    New-FakeExe $clientBuild
    Assert-Equal "repo-root build wins when both trees hold an exe" `
        (Join-Path $rootBuild "TripPlannerApp.exe") `
        (Get-TpAppExePath -RepoRoot $sandbox)

    # 2) An older checkout that only ever built under client/ still resolves.
    Remove-Item -Recurse -Force (Join-Path $sandbox "_work")
    Assert-Equal "client-local build is the fallback, not the default" `
        (Join-Path $clientBuild "TripPlannerApp.exe") `
        (Get-TpAppExePath -RepoRoot $sandbox)

    # 3) A multi-config generator puts the exe under Release/. That fallback
    #    applies inside each root, and the repo root is still searched first.
    Remove-Item -Recurse -Force (Join-Path $sandbox "client")
    New-FakeExe (Join-Path $rootBuild "Release")
    Assert-Equal "Release subdirectory is found inside the repo-root build" `
        (Join-Path $rootBuild "Release\TripPlannerApp.exe") `
        (Get-TpAppExePath -RepoRoot $sandbox)

    New-FakeExe (Join-Path $clientBuild "Release")
    Assert-Equal "a repo-root Release exe still beats a client-local one" `
        (Join-Path $rootBuild "Release\TripPlannerApp.exe") `
        (Get-TpAppExePath -RepoRoot $sandbox)

    # 4) Nothing built: the resolver reports nothing and lets the caller decide
    #    how to fail. It must not invent a path that does not exist.
    Remove-Item -Recurse -Force (Join-Path $sandbox "_work")
    Remove-Item -Recurse -Force (Join-Path $sandbox "client")
    Assert-Equal "an unbuilt tree resolves to nothing" "" (Get-TpAppExePath -RepoRoot $sandbox)
} finally {
    if (Test-Path $sandbox) { Remove-Item -Recurse -Force $sandbox }
}

# 5) Structural: every consumer is on the seam. A second copy of this
#    resolution is how the defect happened, so a copy fails the gate rather
#    than waiting to drift.
$shortcutPath = Join-Path $ClientTools "repair-start-menu-shortcut.ps1"
$shortcutText = Get-Content -Raw -Path $shortcutPath
Assert-True "repair-start-menu-shortcut.ps1 dot-sources the resolver" `
    ($shortcutText -match "app-exe-path\.ps1")
Assert-True "repair-start-menu-shortcut.ps1 holds no build-tree path of its own" `
    ($shortcutText -notmatch "_work")

$captureText = Get-Content -Raw -Path (Join-Path $ClientTools "capture-look-lock.ps1")
Assert-True "capture-look-lock.ps1 dot-sources the resolver" `
    ($captureText -match "app-exe-path\.ps1")
Assert-True "capture-look-lock.ps1 holds no build-tree path of its own" `
    ($captureText -notmatch "_work/build|_work\\build")

# 6) The gate hands the shortcut writer the exact exe it built and checked,
#    so the two cannot disagree even if the build tree later gains a second
#    candidate. This is the assertion that would have caught the stale pin.
$verifyText = Get-Content -Raw -Path (Join-Path (Join-Path $RepoRoot "tools") "verify-ui.ps1")
Assert-True "verify-ui.ps1 passes the exe it built to repair-start-menu-shortcut.ps1" `
    ($verifyText -match "shortcutScript[^`n]*-Exe \`$exe")

if ($script:Failures.Count -gt 0) {
    Write-Host "FAIL app-exe-path"
    foreach ($f in $script:Failures) { Write-Host ("  " + $f) }
    exit 1
}
Write-Host "PASS app-exe-path"
exit 0
