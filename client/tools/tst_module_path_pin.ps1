# Unit test for module-path-pin.ps1. Run by verify-ui.ps1 step 1a.
#
# ASCII ONLY. Same reason as verify-ui.ps1: Windows PowerShell 5.1 reads a
# BOM-less file as ANSI.
#
# The defect this pins down: a PowerShell 7 parent process prepends its own
# module directories to PSModulePath, and every child inherits them. Windows
# PowerShell 5.1 then auto-loads the 7.x Microsoft.PowerShell.Utility manifest
# instead of its own 3.1.0.0 one. That manifest exports a cmdlet set 5.1 cannot
# supply, so Get-FileHash silently does not exist and the artwork manifest
# sha256 step dies mid-gate. Nothing in the gate noticed until line 150.
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "module-path-pin.ps1")

$script:Failures = @()
function Assert-Equal([string]$name, $expected, $actual) {
    if ([string]$expected -ne [string]$actual) {
        $script:Failures += ("{0}`n    expected: {1}`n    actual:   {2}" -f $name, $expected, $actual)
    }
}
function Assert-True([string]$name, $actual) {
    if (-not $actual) { $script:Failures += ("{0}`n    expected true, got false" -f $name) }
}

$deskHome = "C:\Windows\System32\WindowsPowerShell\v1.0"
$deskOwn = "C:\Windows\System32\WindowsPowerShell\v1.0\Modules"
$coreHome = "C:\Program Files\PowerShell\7"
$coreOwn = "C:\Program Files\PowerShell\7\Modules"

# 1) The exact contaminated value this machine hands a child of pwsh 7.
$contaminated = @(
    "E:\OneDrive\Documents\PowerShell\Modules",
    "C:\Program Files\PowerShell\Modules",
    "c:\program files\powershell\7\Modules",
    "E:\OneDrive\Documents\WindowsPowerShell\Modules",
    "C:\Program Files\WindowsPowerShell\Modules",
    "C:\WINDOWS\system32\WindowsPowerShell\v1.0\Modules") -join ';'
$pinned = Get-TpPinnedModulePath -Current $contaminated -PsHomePath $deskHome
Assert-Equal "desktop pin drops every PowerShell 7 module directory" `
    (@($deskOwn,
       "E:\OneDrive\Documents\WindowsPowerShell\Modules",
       "C:\Program Files\WindowsPowerShell\Modules") -join ';') `
    $pinned

# 2) This edition's own module directory leads, whatever the inherited order.
$pinned2 = Get-TpPinnedModulePath -Current "C:\Program Files\WindowsPowerShell\Modules" -PsHomePath $deskHome
Assert-Equal "own module directory is first even when absent from the input" `
    (@($deskOwn, "C:\Program Files\WindowsPowerShell\Modules") -join ';') $pinned2

# 3) WindowsPowerShell is not a PowerShell 7 path. A substring match on
#    "PowerShell" would drop every 5.1 directory and leave the gate with none.
Assert-True "a WindowsPowerShell user directory survives the desktop pin" `
    ($pinned -like "*Documents\WindowsPowerShell\Modules*")

# 4) Symmetric: running under pwsh, the 5.1 directories are the foreign ones.
$pinnedCore = Get-TpPinnedModulePath -Current $contaminated -PsHomePath $coreHome
Assert-Equal "core pin drops every Windows PowerShell module directory" `
    (@($coreOwn,
       "E:\OneDrive\Documents\PowerShell\Modules",
       "C:\Program Files\PowerShell\Modules") -join ';') `
    $pinnedCore

# 5) Idempotent, and no duplicate entries.
Assert-Equal "pinning an already pinned value is a no-op" `
    $pinned (Get-TpPinnedModulePath -Current $pinned -PsHomePath $deskHome)
$dupes = Get-TpPinnedModulePath -Current (@($deskOwn, $deskOwn + "\", "C:\Program Files\WindowsPowerShell\Modules") -join ';') -PsHomePath $deskHome
Assert-Equal "trailing separators do not create duplicates" `
    (@($deskOwn, "C:\Program Files\WindowsPowerShell\Modules") -join ';') $dupes

# 6) Empty and whitespace entries are dropped, not carried through as "".
Assert-Equal "empty entries are dropped" $deskOwn `
    (Get-TpPinnedModulePath -Current ";  ;" -PsHomePath $deskHome)

# 7) The regression itself, reproduced in this process rather than inherited.
#    verify-ui.ps1 has already pinned its own PSModulePath by the time it starts
#    this script, so simply testing what was handed down would assert nothing.
#    Contaminate it the way a pwsh 7 parent does, confirm the fault is real on
#    this machine, then pin and confirm recovery.
$foreign = @()
foreach ($cand in @(
    (Join-Path $env:ProgramFiles "PowerShell\7\Modules"),
    (Join-Path $env:ProgramFiles "PowerShell\Modules"))) {
    if (Test-Path $cand) { $foreign += $cand }
}
if ($foreign.Count -gt 0) {
    $env:PSModulePath = (($foreign + @($env:PSModulePath)) -join ';')
    $probe = & powershell.exe -NoProfile -ExecutionPolicy Bypass -Command `
        "if (Get-Command Get-FileHash -ErrorAction SilentlyContinue) { 'present' } else { 'absent' }"
    Assert-Equal "a PowerShell 7 module directory in front of PSModulePath hides Get-FileHash" `
        "absent" ([string]$probe).Trim()
} else {
    Write-Host "NOTE PowerShell 7 is not installed here; the contamination half of test 7 did not run"
}

Set-TpModulePathPin
Assert-True "Get-FileHash resolves in this process after the pin" `
    ([bool](Get-Command Get-FileHash -ErrorAction SilentlyContinue))
$util = Get-Module -ListAvailable Microsoft.PowerShell.Utility | Select-Object -First 1
Assert-True "the first available Utility manifest belongs to this edition" `
    ($util -and $util.Path -and $util.Path.ToLower().StartsWith($PSHOME.ToLower()))
Assert-True "SHA256 of a known file is computable" `
    ((Get-FileHash -Algorithm SHA256 -Path $PSCommandPath).Hash.Length -eq 64)

if ($script:Failures.Count -gt 0) {
    Write-Host "FAIL module-path-pin"
    foreach ($f in $script:Failures) { Write-Host ("  " + $f) }
    exit 1
}
Write-Host "PASS module-path-pin"
exit 0
