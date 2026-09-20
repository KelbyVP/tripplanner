# Fast inner-loop: configure and build one client test target, then run it.
# Not a gate. tools/verify-ui.ps1 stays the gate.
param(
    [string]$Target = "",
    [switch]$Run
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$vsDev = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat"
$build = Join-Path $root "_work/build-dev"

$cmd = "call `"$vsDev`" -arch=amd64 >NUL && cmake -S `"$root`" -B `"$build`" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64"
if ($Target -ne "") {
    $cmd += " && cmake --build `"$build`" --target $Target"
} else {
    $cmd += " && cmake --build `"$build`""
}
& cmd.exe /c $cmd
if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED"; exit 1 }

if ($Run -and $Target -ne "") {
    $exe = Join-Path $build ("tests\" + $Target + ".exe")
    if (-not (Test-Path $exe)) { $exe = Join-Path $build ("client\tests\" + $Target + ".exe") }
    if (-not (Test-Path $exe)) { $exe = Join-Path $build ("kit\tests\" + $Target + ".exe") }
    if (-not (Test-Path $exe)) { $exe = Join-Path $build ($Target + ".exe") }
    $env:QT_QPA_PLATFORM = "offscreen"
    $env:QT_ASSUME_STDERR_HAS_CONSOLE = "1"
    $env:PATH = "C:\Qt\6.11.1\msvc2022_64\bin;" + $env:PATH
    Remove-Item Env:\TP_URL -ErrorAction SilentlyContinue
    Remove-Item Env:\TP_ARTWORK_PASSWORD -ErrorAction SilentlyContinue
    & $exe
    exit $LASTEXITCODE
}
