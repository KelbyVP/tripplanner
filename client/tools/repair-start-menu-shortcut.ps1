# Rewrite Start Menu TripPlanner.lnk so Explorer and the taskbar can pin it.
# KVP/Marigold shortcuts target the .exe directly (not a .cmd wrapper). Windows
# refuses to pin script shortcuts. DeployQtRuntime + qt.conf beside the exe make
# direct launch safe; check-qt-runtime.ps1 is the gate proof.
param(
    [string]$QtPrefix = "C:\Qt\6.11.1\msvc2022_64"
)
$ErrorActionPreference = "Stop"
$ClientRoot = Split-Path -Parent $PSScriptRoot
$RepoRoot = Split-Path -Parent $ClientRoot
$BuildDir = Join-Path $RepoRoot "_work\build"
if (-not (Test-Path (Join-Path $BuildDir "TripPlannerApp.exe")) -and
    -not (Test-Path (Join-Path $BuildDir "Release\TripPlannerApp.exe"))) {
    $BuildDir = Join-Path $ClientRoot "_work\build"
}
$Exe = Join-Path $BuildDir "TripPlannerApp.exe"
if (-not (Test-Path $Exe)) {
    $Exe = Join-Path $BuildDir "Release\TripPlannerApp.exe"
}
if (-not (Test-Path $Exe)) {
    throw "TripPlannerApp.exe not in $BuildDir - build the client first (verify-ui.ps1 or cmake --build)."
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
