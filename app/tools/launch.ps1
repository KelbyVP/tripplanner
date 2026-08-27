# Start TripPlannerApp with the compile-kit Qt on PATH.
# Start Menu / taskbar pins must target TripPlannerApp.exe directly (see
# repair-start-menu-shortcut.ps1). This wrapper is for terminal dev only.
param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$AppArgs
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "..\..\client\tools\artwork-channel-env.ps1")
Import-ArtworkChannelEnv
$RepoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$BuildDir = Join-Path $RepoRoot "_work/build"
$Exe = Join-Path $BuildDir "TripPlannerApp.exe"
if (-not (Test-Path $Exe)) {
    $Exe = Join-Path $BuildDir "Release\TripPlannerApp.exe"
}
if (-not (Test-Path $Exe)) {
    Write-Host "FAIL launch: TripPlannerApp.exe is not in $BuildDir. Build the client first."
    exit 1
}

$exeDir = Split-Path -Parent $Exe
$conf = Join-Path $exeDir "qt.conf"
if (Test-Path $conf) {
    $prefixLine = Get-Content $conf | Where-Object { $_ -match "^\s*Prefix\s*=" } | Select-Object -First 1
    if ($prefixLine) {
        $prefix = (($prefixLine -split "=", 2)[1]).Trim().Trim('"') -replace "/", "\"
        if ($prefix -and $prefix -ne "." ) {
            $kitBin = Join-Path $prefix "bin"
            if (Test-Path $kitBin) {
                $env:PATH = $kitBin + ";" + $env:PATH
            }
        }
    }
}

Set-Location $exeDir
if ($AppArgs -and $AppArgs.Count -gt 0) {
    & $Exe @AppArgs
} else {
    & $Exe
}
exit $LASTEXITCODE
