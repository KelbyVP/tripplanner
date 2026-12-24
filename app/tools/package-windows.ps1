# ASCII only. Windows PowerShell 5.1.
# Build and package the Windows x64 Release portable bundle AND per-user Inno Setup
# installer into _work/dist.
param(
    [string]$Version = "",
    [string]$QtPrefix = "",
    [string]$BuildDir = "",
    [string]$Ninja = "",
    [string]$Iscc = ""
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
. (Join-Path $repoRoot "tools\qt-kit.ps1")
if (-not $QtPrefix) { $QtPrefix = Resolve-TpQtPrefix }
if (-not $QtPrefix) { throw "No Qt kit found. Pass -QtPrefix." }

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

# Ensure ONNX Runtime and clip_vision_int8.onnx are fetched before CMake configures.
$ortCacheRoot = if ($env:TP_ORT_WIN_ROOT) { $env:TP_ORT_WIN_ROOT } else { Join-Path $env:LOCALAPPDATA "TripPlanner\ort-cache\win-x64-1.21.0" }
$ortCachedDll = Join-Path $ortCacheRoot "lib\onnxruntime.dll"
$clipAssetPath = Join-Path $repoRoot "app\assets\models\clip_vision_int8.onnx"
if ((-not (Test-Path -LiteralPath $ortCachedDll)) -or (-not (Test-Path -LiteralPath $clipAssetPath))) {
    $fetchScript = Join-Path $PSScriptRoot "fetch-models.ps1"
    if (-not (Test-Path -LiteralPath $fetchScript)) {
        throw "Missing fetch-models.ps1 at $fetchScript"
    }
    Write-Host "Fetching pinned ONNX Runtime and screening model..."
    & $fetchScript
    if ($LASTEXITCODE -ne 0) {
        throw "fetch-models.ps1 failed ($LASTEXITCODE)"
    }
}

# VsDevCmd: same candidate order as tools/toolchain.ps1.
$vsDev = $null
$vsCandidates = @(
    "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
)
foreach ($cand in $vsCandidates) {
    if (Test-Path -LiteralPath $cand) { $vsDev = $cand; break }
}
if (-not $vsDev) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path -LiteralPath $vswhere) {
        $installPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($installPath) {
            $cand = Join-Path $installPath.Trim() "Common7\Tools\VsDevCmd.bat"
            if (Test-Path -LiteralPath $cand) { $vsDev = $cand }
        }
    }
}
if (-not $vsDev) { throw "Missing VsDevCmd.bat" }

$cmake = "C:\Program Files\CMake\bin\cmake.exe"
if (-not (Test-Path -LiteralPath $cmake)) {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if (-not $cmd) { throw "Missing cmake.exe" }
    $cmake = $cmd.Source
}

$ninjaExe = $null
$ninjaCandidates = @()
if ($Ninja) { $ninjaCandidates += $Ninja }
if ($env:NINJA_EXE) { $ninjaCandidates += $env:NINJA_EXE }
$ninjaCandidates += @("D:\SDKs\Qt\Tools\Ninja\ninja.exe", "C:\Qt\Tools\Ninja\ninja.exe")
foreach ($cand in $ninjaCandidates) {
    if ($cand -and (Test-Path -LiteralPath $cand -PathType Container)) { $cand = Join-Path $cand "ninja.exe" }
    if ($cand -and (Test-Path -LiteralPath $cand)) { $ninjaExe = $cand; break }
}
if (-not $ninjaExe) {
    $cmd = Get-Command ninja -ErrorAction SilentlyContinue
    if ($cmd) { $ninjaExe = $cmd.Source }
}
if (-not $ninjaExe) { throw "Missing ninja.exe. Pass -Ninja." }
$ninjaDir = Split-Path -Parent $ninjaExe

# Run the build through cmd with no console window of its own.
$buildCmd = @"
@echo off
call "$vsDev" -arch=amd64 -host_arch=amd64 >nul
set PATH=$ninjaDir;%PATH%
"$cmake" -S "$repoRoot" -B "$BuildDir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QtPrefix" -DCMAKE_MAKE_PROGRAM="$ninjaExe"
if errorlevel 1 exit /b 1
"$cmake" --build "$BuildDir" --config Release
if errorlevel 1 exit /b 1
"@
$cmdPath = Join-Path $env:TEMP ("tp-package-windows-" + [guid]::NewGuid().ToString("N") + ".cmd")
Set-Content -LiteralPath $cmdPath -Value $buildCmd -Encoding ASCII
try {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = Join-Path $env:SystemRoot "System32\cmd.exe"
    $psi.Arguments = '/d /c "' + $cmdPath + '"'
    $psi.WorkingDirectory = $repoRoot
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $proc = New-Object System.Diagnostics.Process
    $proc.StartInfo = $psi
    [void]$proc.Start()
    $outTask = $proc.StandardOutput.ReadToEndAsync()
    $errTask = $proc.StandardError.ReadToEndAsync()
    $proc.WaitForExit()
    $buildOut = $outTask.Result + $errTask.Result
    $buildCode = $proc.ExitCode
} finally {
    Remove-Item -LiteralPath $cmdPath -Force -ErrorAction SilentlyContinue
}
if ($buildCode -ne 0) {
    $tail = @($buildOut -split "\r?\n" | Select-Object -Last 40) -join [Environment]::NewLine
    throw ("Windows Release build failed ($buildCode)" + [Environment]::NewLine + $tail)
}
Write-Host "PASS build Release"

$exeCandidates = @(
    (Join-Path $BuildDir "TripPlannerApp.exe"),
    (Join-Path $BuildDir "app\TripPlannerApp.exe"),
    (Join-Path $BuildDir "Release\TripPlannerApp.exe"),
    (Join-Path $BuildDir "app\Release\TripPlannerApp.exe")
)
$exePath = $exeCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $exePath) { throw "TripPlannerApp.exe not found under $BuildDir" }

$stageDir = Join-Path $repoRoot "_work\stage-windows-x64"
if (Test-Path -LiteralPath $stageDir) { Remove-Item -LiteralPath $stageDir -Recurse -Force }
New-Item -ItemType Directory -Path $stageDir | Out-Null

$exeDir = Split-Path -Parent $exePath
Copy-Item -LiteralPath $exePath -Destination (Join-Path $stageDir "TripPlannerApp.exe") -Force

$ortCandidates = @(
    (Join-Path $exeDir "onnxruntime.dll"),
    $ortCachedDll
)
$resolvedOrtDll = $ortCandidates | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -First 1
if ($resolvedOrtDll) {
    Copy-Item -LiteralPath $resolvedOrtDll -Destination (Join-Path $stageDir "onnxruntime.dll") -Force
}
$stagedOrtDll = Join-Path $stageDir "onnxruntime.dll"
if (-not (Test-Path -LiteralPath $stagedOrtDll)) {
    throw "FAIL-CLOSED: onnxruntime.dll is missing after Release build ($stagedOrtDll)"
}

if (Test-Path -LiteralPath $clipAssetPath) {
    $stageModelsDir = Join-Path $stageDir "models"
    New-Item -ItemType Directory -Force -Path $stageModelsDir | Out-Null
    Copy-Item -LiteralPath $clipAssetPath -Destination (Join-Path $stageModelsDir "clip_vision_int8.onnx") -Force
}

$windeploy = Join-Path $QtPrefix "bin\windeployqt.exe"
if (-not (Test-Path -LiteralPath $windeploy)) { throw "Missing windeployqt.exe at $windeploy" }
& $windeploy --release --no-translations --qmldir (Join-Path $repoRoot "app\qml") --qmldir (Join-Path $repoRoot "client\qml") --qmldir (Join-Path $repoRoot "features") (Join-Path $stageDir "TripPlannerApp.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed ($LASTEXITCODE)" }

$distDir = Join-Path $repoRoot "_work\dist"
if (-not (Test-Path -LiteralPath $distDir)) { New-Item -ItemType Directory -Path $distDir | Out-Null }

# 1. Portable archive: TripPlanner-<Version>-windows-x64.zip
$zipName = "TripPlanner-$Version-windows-x64.zip"
$zipPath = Join-Path $distDir $zipName
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
Compress-Archive -Path (Join-Path $stageDir "*") -DestinationPath $zipPath -Force
$zipSha256 = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLower()
$zipSize = (Get-Item -LiteralPath $zipPath).Length
Write-Host ("PASS  windows-x64 zip:   {0} ({1} bytes, sha256={2})" -f $zipPath, $zipSize, $zipSha256)

# 2. Per-user Inno Setup installer: TripPlanner-<Version>-Setup.exe
$isccCandidates = @()
if ($Iscc) { $isccCandidates += $Iscc }
$isccCandidates += @(
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe",
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
)
$isccExe = $isccCandidates | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -First 1
if (-not $isccExe) {
    throw "Missing Inno Setup 6 compiler (ISCC.exe). Install Inno Setup 6 or pass -Iscc."
}
$issPath = Join-Path $repoRoot "app\installer\TripPlannerSetup.iss"
if (-not (Test-Path -LiteralPath $issPath)) {
    throw "Missing Inno Setup script at $issPath"
}
$setupName = "TripPlanner-$Version-Setup.exe"
$setupPath = Join-Path $distDir $setupName
if (Test-Path -LiteralPath $setupPath) { Remove-Item -LiteralPath $setupPath -Force }

& $isccExe "/Q" ("/DMyAppVersion=" + $Version) ("/DStageDir=" + $stageDir) ("/DDistDir=" + $distDir) $issPath
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $setupPath)) {
    throw "ISCC.exe failed to produce $setupPath (exit $LASTEXITCODE)"
}
Copy-Item -LiteralPath $setupPath -Destination (Join-Path $distDir "TripPlanner-Setup.exe") -Force
$setupSha256 = (Get-FileHash -LiteralPath $setupPath -Algorithm SHA256).Hash.ToLower()
$setupSize = (Get-Item -LiteralPath $setupPath).Length
Write-Host ("PASS  windows-x64 setup: {0} ({1} bytes, sha256={2})" -f $setupPath, $setupSize, $setupSha256)
