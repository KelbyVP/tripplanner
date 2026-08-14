# Start TripPlannerApp with the compile-kit Qt on PATH.
# Why: a shortcut that points at the exe uses the ambient PATH. That PATH
# can load C:\Program Files\Perforce Qt 6.5.3 (or another C:\Qt kit) and
# the process dies before main(). The build also copies the kit DLLs next
# to the exe; this wrapper is the second belt.
param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$AppArgs
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "artwork-channel-env.ps1")
Import-ArtworkChannelEnv
$ClientRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $ClientRoot "build"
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
