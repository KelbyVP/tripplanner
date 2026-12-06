# Brief 06 client verify - separate from server tools\verify.ps1
#
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a UTF-8
# em dash decodes to a curly quote that terminates a string early and breaks
# parsing. Do not put non-ASCII characters in this file.
#
# Coverage floor is 99 percent lines (CLAUDE.md). Override with -MinLineCoverage
# to measure without gating. Do not lower the default in this file to make a red
# gate green. MSVC and OpenCppCoverage report line coverage only. There is no
# branch number for this client, so this gate enforces lines only.
param(
    [string]$QtPrefix = "",
    [string]$Config = "Release",
    [string]$TestConfig = "Debug",
    [double]$MinLineCoverage = 99,
    [double]$MinBranchCoverage = 0,
    [string]$CTestExe = "C:\Program Files\CMake\bin\ctest.exe",
    [string]$CoverageExe = ""
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$ClientRoot = Join-Path $RepoRoot "client"
$ClientTools = Join-Path $ClientRoot "tools"
Set-Location $RepoRoot
. (Join-Path $PSScriptRoot "qt-kit.ps1")
if (-not $QtPrefix) { $QtPrefix = Resolve-TpQtPrefix }

# 0) Pin PSModulePath to this edition before anything else runs.
# PSModulePath is inherited, and a PowerShell 7 parent prepends its own module
# directories to it. Windows PowerShell 5.1 then auto-loads the 7.x
# Microsoft.PowerShell.Utility manifest rather than its own, and Get-FileHash
# ceases to exist - which is how this gate came to die at the artwork manifest
# sha256 check with "The term 'Get-FileHash' is not recognized". Same class as
# the Qt runtime pin in step 5c: ambient environment choosing a dependency
# build. See module-path-pin.ps1. Every child powershell.exe below inherits the
# pinned value.
. (Join-Path $ClientTools "module-path-pin.ps1")
Set-TpModulePathPin

# Fail closed on the pin itself. Without this, a broken pin surfaces hundreds of
# lines later as a missing tool instead of as the module-path fault it is.
$requiredCmdlets = @("Get-FileHash", "Select-String", "ConvertFrom-Json", "Get-Content", "Set-Content")
$missingCmdlets = @()
foreach ($c in $requiredCmdlets) {
    if (-not (Get-Command $c -ErrorAction SilentlyContinue)) { $missingCmdlets += $c }
}
if ($missingCmdlets.Count -gt 0) {
    Write-Host "FAIL module-path"
    Write-Host ("  cmdlets missing after the pin: " + ($missingCmdlets -join ", "))
    Write-Host ("  PSHOME:        " + $PSHOME)
    Write-Host ("  PSModulePath:  " + $env:PSModulePath)
    exit 1
}

# Every temp file this script makes is listed here and removed on every exit path.
$script:TempFiles = @()
function Remove-TempFiles {
    foreach ($f in $script:TempFiles) {
        if ($f -and (Test-Path $f)) { Remove-Item -Force $f -ErrorAction SilentlyContinue }
    }
}
# $script:UiFailed is the process-level fail flag. Windows PowerShell 5.1
# does not stop a powershell.exe -File script when a function or a
# dot-sourced file calls `exit 1`; the statement returns, later steps
# still run, and the orchestrator prints PASS and exits 0. Write-Fail
# throws instead, and the success path is gated on this flag.
$script:UiFailed = $false
function Write-Fail([string]$msg) {
    Write-Host "FAIL $msg"
    $script:UiFailed = $true
    Remove-TempFiles
    throw "VERIFY-UI FAIL"
}

# Every native command this gate runs goes through this. Defect D-17.
#
# $ErrorActionPreference is "Stop" above, and Windows PowerShell 5.1 turns a
# native command's stderr into an ErrorRecord whenever the enclosing pipeline
# redirects a stream. `verify-ui.ps1 *>&1 | Tee-Object` and
# `$out = & verify-ui.ps1 2>&1` are how every logged run of this gate is
# invoked, so under "Stop" the first stderr line out of cmake, of python, or of
# a child powershell.exe is a TERMINATING error. The gate then dies mid-step
# with no FAIL line at all. cmake writes ordinary warnings to stderr, so the
# run ended inside the configure step and read exactly like a build failure the
# tree never had - a gate accusing the code of its own fault.
#
# Four steps used to save and restore the preference by hand, each carrying its
# own copy of that reason, and eleven other native calls carried nothing. One
# helper owns it now, and host/tests/tools/verify_ui_native_calls.test.js fails
# the server gate if a native call is written outside it, or if a second
# save-and-restore appears.
#
# The engine sets $LASTEXITCODE in the global scope, so it survives the call
# and every step below still reads it exactly as it did before.
#
# The save-and-restore below is deliberately belt AND braces, and a mutation run
# says so: deleting the restore changes nothing, because a bare assignment
# writes a FUNCTION-scoped variable that PowerShell unwinds on return anyway.
# It is here for the next edit, not for this one - anyone who reaches for
# $script: or $global: (which is what a person tries first when the scoping
# surprises them) would otherwise leave the whole rest of the gate running
# under "Continue", and a gate that stops failing closed is worse than the
# defect this helper fixes. The test pins the PROPERTY - the preference is
# "Stop" again on return, throw or no throw - not the implementation, and it
# does go red on a $script: relax with no restore.
function Invoke-Native([scriptblock]$Body) {
    $prev = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try { & $Body } finally { $ErrorActionPreference = $prev }
}

try {
Write-Host "TripPlanner client verify-ui (Briefs 06, 08, 09, and 10)"
Write-Host "Qt kit: $QtPrefix"

# C++ duplication gate. jscpd reads bodies, so a copy behind a rename still
# fails. Scope is the C++ this gate owns: kit, client, features, app, and the
# host channel sources at the top of host/. The server gate keeps its own
# jscpd paths (host/pb_hooks and host/tools) and this step does not change them.
# kit/vendor is third-party source this repository does not author. A repeated
# shape there is the upstream project, not a copy introduced here.
$cppDupMinLines = 20
$cppDupThreshold = 0
$cppDupIgnore = @(
    # Vendored. sync and the drift gate already own kit/vendor. A repeated
    # shape inside an upstream tree is data this repository did not write.
    "**/kit/vendor/**"
)
$cppDupPaths = @("kit", "client", "features", "app")
$hostCpp = Get-ChildItem -Path (Join-Path $RepoRoot "host") -File |
    Where-Object { $_.Extension -in @(".h", ".cpp") }
foreach ($f in $hostCpp) { $cppDupPaths += ("host/" + $f.Name) }
$cppDupExe = Join-Path $RepoRoot "node_modules\.bin\jscpd.cmd"
if (-not (Test-Path $cppDupExe)) {
    Write-Fail "jscpd missing at $cppDupExe - run npm install (it is a devDependency)"
}
$cppDupOut = Join-Path $env:TEMP "tp-verify-ui-jscpd-out.txt"
$cppDupErr = Join-Path $env:TEMP "tp-verify-ui-jscpd-err.txt"
$script:TempFiles += @($cppDupOut, $cppDupErr)
$cppDupArgs = @(
    "--format", "cpp",
    "--min-lines", "$cppDupMinLines",
    "--threshold", "$cppDupThreshold",
    "--reporters", "console",
    "--no-colors",
    "--no-tips",
    "--ignore", ($cppDupIgnore -join ","),
    "--pattern", "**/*.{h,hpp,cpp,cc,cxx}"
) + $cppDupPaths
$cppDupProc = Start-Process -FilePath $cppDupExe `
    -ArgumentList $cppDupArgs `
    -WorkingDirectory $RepoRoot `
    -RedirectStandardOutput $cppDupOut -RedirectStandardError $cppDupErr `
    -PassThru -NoNewWindow -Wait
$cppDupText = ""
if (Test-Path $cppDupOut) { $cppDupText = Get-Content $cppDupOut -Raw }
if (Test-Path $cppDupErr) { $cppDupText += "`n" + (Get-Content $cppDupErr -Raw) }
$cppDupClones = $null
if ($cppDupText -match '(?m)^Found\s+(\d+)\s+clones\.') { $cppDupClones = [int]$Matches[1] }
if ($cppDupProc.ExitCode -ne 0) {
    Write-Host $cppDupText
    Write-Fail ("duplicated C++: jscpd --format cpp --min-lines {0} --threshold {1}" -f `
        $cppDupMinLines, $cppDupThreshold)
}
if ($null -eq $cppDupClones) {
    Write-Host $cppDupText
    Write-Fail "could not parse the C++ jscpd clone count (fail closed)"
}
if ($cppDupClones -ne 0) {
    Write-Host $cppDupText
    Write-Fail ("jscpd found {0} C++ clones at --min-lines {1}" -f $cppDupClones, $cppDupMinLines)
}

. (Join-Path $PSScriptRoot "gates\ui-static.ps1")
. (Join-Path $PSScriptRoot "gates\ui-content.ps1")
. (Join-Path $PSScriptRoot "toolchain.ps1")
. (Join-Path $PSScriptRoot "build.ps1")
. (Join-Path $PSScriptRoot "coverage.ps1")
} catch {
    if ($script:UiFailed -or [string]$_.Exception.Message -eq "VERIFY-UI FAIL") {
        exit 1
    }
    throw
}
if ($script:UiFailed) { exit 1 }

Remove-TempFiles
Write-Host ("PASS verify-ui  tests {0}/{0}  coverage line {1} floor {2}  branch n/a (MSVC reports no branch number)" -f `
    $testsTotal, $lineCov, $MinLineCoverage)
exit 0
