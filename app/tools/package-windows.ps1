# ASCII only. Windows PowerShell 5.1.
# Build and package the Windows x64 Release portable bundle into _work/dist.
param(
    [string]$Version = "",
    [string]$QtPrefix = "",
    [string]$BuildDir = ""
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
. (Join-Path $repoRoot "tools\qt-kit.ps1")
if (-not $QtPrefix) { $QtPrefix = Resolve-TpQtPrefix }

$cmakeLists = Join-Path $repoRoot "CMakeLists.txt"
$cmakeText = Get-Content -LiteralPath $cmakeLists -Raw
if (-not $Version) {
    if ($cmakeText -match 'project\(TripPlanner\s+VERSION\s+([0-9.]+)') {
        $Version = $Matches[1]
    } else {
        throw "Cannot determine version from CMakeLists.txt"
    }
}

if (-not $BuildDir) { $BuildDir = Join-Path $repoRoot "_work\build-release" }
& (Join-Path $repoRoot "tools\build.ps1") -Config Release -BuildDir $BuildDir -QtPrefix $QtPrefix -NoTests
if ($LASTEXITCODE -ne 0) { throw "Windows Release build failed ($LASTEXITCODE)" }

$exeCandidates = @(
    (Join-Path $BuildDir "app\TripPlannerApp.exe"),
    (Join-Path $BuildDir "app\Release\TripPlannerApp.exe")
)
$exePath = $exeCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $exePath) { throw "TripPlannerApp.exe not found under $BuildDir" }

$stageDir = Join-Path $repoRoot "_work\stage-windows-x64"
if (Test-Path -LiteralPath $stageDir) { Remove-Item -LiteralPath $stageDir -Recurse -Force }
New-Item -ItemType Directory -Path $stageDir | Out-Null

$exeDir = Split-Path -Parent $exePath
Copy-Item -LiteralPath $exePath -Destination (Join-Path $stageDir "TripPlannerApp.exe") -Force
$ortDll = Join-Path $exeDir "onnxruntime.dll"
if (Test-Path -LiteralPath $ortDll) {
    Copy-Item -LiteralPath $ortDll -Destination (Join-Path $stageDir "onnxruntime.dll") -Force
}

$windeploy = Join-Path $QtPrefix "bin\windeployqt.exe"
if (-not (Test-Path -LiteralPath $windeploy)) { throw "Missing windeployqt.exe at $windeploy" }
& $windeploy --release --no-translations --qmldir (Join-Path $repoRoot "app\qml") --qmldir (Join-Path $repoRoot "client\qml") --qmldir (Join-Path $repoRoot "features") (Join-Path $stageDir "TripPlannerApp.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed ($LASTEXITCODE)" }

$distDir = Join-Path $repoRoot "_work\dist"
if (-not (Test-Path -LiteralPath $distDir)) { New-Item -ItemType Directory -Path $distDir | Out-Null }
$zipName = "TripPlanner-$Version-windows-x64.zip"
$zipPath = Join-Path $distDir $zipName
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
Compress-Archive -Path (Join-Path $stageDir "*") -DestinationPath $zipPath -Force
$sha256 = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLower()
$size = (Get-Item -LiteralPath $zipPath).Length
Write-Host ("PASS  windows-x64 package: {0} ({1} bytes, sha256={2})" -f $zipPath, $size, $sha256)
