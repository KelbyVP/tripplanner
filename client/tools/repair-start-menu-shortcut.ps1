# Rewrite Start Menu TripPlanner.lnk so Explorer and the taskbar can pin it.
# KVP/Marigold shortcuts target the .exe directly (not a .cmd wrapper). Windows
# refuses to pin script shortcuts. DeployQtRuntime + qt.conf beside the exe make
# direct launch safe; check-qt-runtime.ps1 is the gate proof.
# -Exe is how tools/verify-ui.ps1 calls this: it hands over the exact binary it
# just built and just proved with check-qt-runtime.ps1, so the tile cannot end
# up on a different one. Called by hand with no -Exe, the shared resolver picks
# the same build the gate would have.
param(
    [string]$QtPrefix = "C:\Qt\6.11.1\msvc2022_64",
    [string]$Exe = ""
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "app-exe-path.ps1")
$RepoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $Exe) { $Exe = Get-TpAppExePath -RepoRoot $RepoRoot }
if (-not $Exe -or -not (Test-Path $Exe)) {
    throw "TripPlannerApp.exe not found under $RepoRoot - build the client first (verify-ui.ps1 or cmake --build)."
}
$ExeDir = Split-Path -Parent $Exe

$runtimeScript = Join-Path $PSScriptRoot "check-qt-runtime.ps1"
if (Test-Path $runtimeScript) {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $runtimeScript -Exe $Exe -QtPrefix $QtPrefix
    if ($LASTEXITCODE -ne 0) { throw "qt-runtime check failed; fix the build before writing the shortcut." }
}

$programs = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs"
New-Item -ItemType Directory -Force -Path $programs | Out-Null
$lnkPath = Join-Path $programs "TripPlanner.lnk"

$shell = New-Object -ComObject WScript.Shell
$sc = $shell.CreateShortcut($lnkPath)
$sc.TargetPath = $Exe
$sc.WorkingDirectory = $ExeDir
$sc.IconLocation = "$Exe,0"
$sc.Description = "TripPlanner"
$sc.Save()

Write-Host "Start Menu shortcut -> $lnkPath"
Write-Host "  Target=$($sc.TargetPath)"
Write-Host "  WorkDir=$($sc.WorkingDirectory)"
Write-Host "  Icon=$($sc.IconLocation)"
Write-Host "Pin from Start Menu or right-click the running app on the taskbar."
