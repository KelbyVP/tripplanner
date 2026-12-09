# ASCII only. Windows PowerShell 5.1.
# Build and package the Windows x64 Release portable bundle into _work/dist.
# Runs standalone. It used to call tools/build.ps1, which is dot-sourced by
# tools/verify-ui.ps1 and needs that script's scope ($VsDev, $NinjaDir,
# Invoke-Native), so a standalone run failed with "Invoke-Native is not
# recognized". The build now runs here: VsDevCmd, cmake configure, cmake build.
param(
    [string]$Version = "",
    [string]$QtPrefix = "",
    [string]$BuildDir = "",
    [string]$Ninja = ""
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
    $vswhere = Join-Path \${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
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

# The app lands at the build root (qt_add_executable in app/ with no output
# directory change). Older layouts put it under app\ or app\Release\.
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
