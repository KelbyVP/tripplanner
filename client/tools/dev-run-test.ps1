# Runs one already-built client test binary out of build-dev, headless, with the
# Qt DLLs on PATH and the two ambient TP_ variables stripped the way ctest does.
# Not a gate. tools/verify-ui.ps1 stays the gate.
param([Parameter(Mandatory = $true)][string]$Name)
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$exe = Join-Path $root ("_work/build-dev\" + $Name + ".exe")
if (-not (Test-Path $exe)) { Write-Host "no such binary: $exe"; exit 1 }
$env:PATH = "C:\Qt\6.11.1\msvc2022_64\bin;" + $env:PATH
$env:QT_QPA_PLATFORM = "offscreen"
$env:QT_ASSUME_STDERR_HAS_CONSOLE = "1"
$env:QT_FORCE_STDERR_LOGGING = "1"
Remove-Item Env:\TP_URL -ErrorAction SilentlyContinue
Remove-Item Env:\TP_ARTWORK_PASSWORD -ErrorAction SilentlyContinue
& $exe
exit $LASTEXITCODE
