# Brief 06 client verify — separate from server tools\verify.ps1
param(
    [string]$QtPrefix = "C:\Qt\6.8.3\msvc2022_64",
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"
$ClientRoot = Split-Path -Parent $PSScriptRoot
Set-Location $ClientRoot

Write-Host "TripPlanner client verify-ui (Brief 06)"
Write-Host "Qt kit: $QtPrefix"

# 1) No network libs in sources (CMake may mention Network only inside FATAL_ERROR guard)
$netHits = @()
Get-ChildItem -Path (Join-Path $ClientRoot "src") -Recurse -Include *.cpp,*.h -ErrorAction SilentlyContinue | ForEach-Object {
    $hits = Select-String -Path $_.FullName -Pattern "QNetwork|QHttp|PocketBase|:8091|http://"
    foreach ($h in $hits) { $netHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }
}
Get-ChildItem -Path (Join-Path $ClientRoot "qml") -Recurse -Include *.qml -ErrorAction SilentlyContinue | ForEach-Object {
    $hits = Select-String -Path $_.FullName -Pattern "XMLHttpRequest|WebSocket|http://"
    foreach ($h in $hits) { $netHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }
}
# CMake: only fail if a find_package/link pulls Network (not the forbid guard)
$cmakeHits = Select-String -Path (Join-Path $ClientRoot "CMakeLists.txt") -Pattern "find_package\(Qt6.*Network|Qt6::Network|Qt6::Http"
foreach ($h in $cmakeHits) { $netHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }

if ($netHits.Count -gt 0) {
    Write-Host "FAIL no-network assert"
    $netHits | ForEach-Object { Write-Host "  $_" }
    exit 1
}
Write-Host "PASS no-network"

# 2) Fixture labeling
$fx = Get-Content (Join-Path $ClientRoot "fixtures\escape_day6.json") -Raw
if ($fx -notmatch "design fixture - not sync") {
    Write-Host "FAIL fixture label"
    exit 1
}
Write-Host "PASS fixture-label"

# 3) Word budget
python (Join-Path $PSScriptRoot "word_budget_check.py")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 4) Contrast
python (Join-Path $PSScriptRoot "contrast_check.py")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 5) Configure + build
$BuildDir = Join-Path $ClientRoot "build"
$VsDev = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat"
if (-not (Test-Path $VsDev)) {
    Write-Host "FAIL missing VsDevCmd at $VsDev"
    exit 1
}

$configure = @"
call "$VsDev" -arch=amd64 -host_arch=amd64 >nul
set PATH=C:\Qt\Tools\Ninja;%PATH%
cmake -S "$ClientRoot" -B "$BuildDir" -G Ninja -DCMAKE_BUILD_TYPE=$Config -DCMAKE_PREFIX_PATH="$QtPrefix"
if errorlevel 1 exit /b 1
cmake --build "$BuildDir" --config $Config
if errorlevel 1 exit /b 1
"@
$cmdPath = Join-Path $env:TEMP "tp-verify-ui-build.cmd"
Set-Content -Path $cmdPath -Value $configure -Encoding ASCII
cmd /c $cmdPath
if ($LASTEXITCODE -ne 0) {
    Write-Host "FAIL build"
    exit $LASTEXITCODE
}
Write-Host "PASS build"

$exe = Join-Path $BuildDir "TripPlannerApp.exe"
if (-not (Test-Path $exe)) {
    $exe = Join-Path $BuildDir "$Config\TripPlannerApp.exe"
}
if (-not (Test-Path $exe)) {
    Write-Host "FAIL missing exe"
    exit 1
}
Write-Host "PASS exe-present"
Write-Host "PASS verify-ui"
exit 0
