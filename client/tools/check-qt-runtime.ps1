# ASCII ONLY. Same reason as verify-ui.ps1: Windows PowerShell 5.1.
#
# Why: Explorer and pinned shortcuts start TripPlannerApp.exe with the
# ambient PATH. C:\Program Files\Perforce ships Qt 6.5.3 DLLs. Those load
# before any C:\Qt kit and do not export the AOT QML symbols the exe
# imports. This check fails if the build did not pin the compile kit.
param(
    [Parameter(Mandatory = $true)]
    [string]$Exe,
    [Parameter(Mandatory = $true)]
    [string]$QtPrefix
)

$ErrorActionPreference = "Stop"

function Write-Fail([string]$msg) {
    Write-Host "FAIL qt-runtime $msg"
    exit 1
}

function Normalize-Prefix([string]$p) {
    $p = $p.Trim().Trim('"')
    $p = $p -replace "/", "\"
    if (-not $p) { return "" }
    return [System.IO.Path]::GetFullPath($p).TrimEnd("\")
}

if (-not (Test-Path $Exe)) { Write-Fail "missing exe $Exe" }
$exeDir = Split-Path -Parent $Exe
$conf = Join-Path $exeDir "qt.conf"
if (-not (Test-Path $conf)) { Write-Fail "missing qt.conf beside exe" }

$prefixLine = Get-Content $conf | Where-Object { $_ -match "^\s*Prefix\s*=" } | Select-Object -First 1
if (-not $prefixLine) { Write-Fail "qt.conf has no Prefix" }
$confPrefix = Normalize-Prefix (($prefixLine -split "=", 2)[1])
$wantPrefix = Normalize-Prefix $QtPrefix
if ($confPrefix -ne $wantPrefix) {
    Write-Fail ("qt.conf Prefix {0} != kit {1}" -f $confPrefix, $wantPrefix)
}

$kitCore = Join-Path $QtPrefix "bin\Qt6Core.dll"
$kitQml = Join-Path $QtPrefix "bin\Qt6Qml.dll"
if (-not (Test-Path $kitCore)) { Write-Fail "kit Qt6Core.dll missing at $kitCore" }
if (-not (Test-Path $kitQml)) { Write-Fail "kit Qt6Qml.dll missing at $kitQml" }
$kitCoreVer = (Get-Item $kitCore).VersionInfo.FileVersion
$kitQmlVer = (Get-Item $kitQml).VersionInfo.FileVersion

foreach ($name in @("Qt6Core.dll", "Qt6Qml.dll", "Qt6Gui.dll")) {
    $local = Join-Path $exeDir $name
    if (-not (Test-Path $local)) { Write-Fail "missing local $name (windeployqt did not run)" }
    $got = (Get-Item $local).VersionInfo.FileVersion
    $want = (Get-Item (Join-Path $QtPrefix "bin\$name")).VersionInfo.FileVersion
    if ($got -ne $want) {
        Write-Fail ("{0} FileVersion {1} != kit {2}" -f $name, $got, $want)
    }
}

# Hostile PATH: a different C:\Qt kit first, then the rest of PATH with
# every C:\Qt\* removed. Perforce stays on PATH. Local DLLs must still win.
$wrongBins = @(
    "C:\Qt\6.11.1\msvc2022_64\bin",
    "C:\Qt\6.10.3\msvc2022_64\bin",
    "C:\Qt\6.8.3\msvc2022_64\bin"
)
$wrong = $null
foreach ($c in $wrongBins) {
    if ((Test-Path (Join-Path $c "Qt6Core.dll")) -and
        ((Normalize-Prefix (Split-Path $c -Parent)) -ne $wantPrefix)) {
        $wrong = $c
        break
    }
}

$parts = @()
if ($wrong) { $parts += $wrong }
foreach ($p in ($env:PATH -split ";")) {
    if (-not $p) { continue }
    if ($p -like "C:\Qt\*") { continue }
    $parts += $p
}

$oldPath = $env:PATH
$oldPlat = $env:QT_QPA_PLATFORM
$oldCons = $env:QT_ASSUME_STDERR_HAS_CONSOLE
$oldForce = $env:QT_FORCE_STDERR_LOGGING
try {
    $env:PATH = ($parts -join ";")
    $env:QT_QPA_PLATFORM = "offscreen"
    $env:QT_ASSUME_STDERR_HAS_CONSOLE = "1"
    $env:QT_FORCE_STDERR_LOGGING = "1"
    # The smoke checks DLL resolution, not painting. Offscreen keeps the gate
    # from opening an app window on the desk it runs on.
    if (-not $env:QT_QPA_PLATFORM) { $env:QT_QPA_PLATFORM = "offscreen" }
    # Call operator: Start-Process -PassThru can leave ExitCode unset after
    # WaitForExit, and $null -ne 0 is true, so the gate would fail closed
    # on a successful smoke.
    $prevLoc = Get-Location
    try {
        Set-Location $exeDir
        & $Exe --smoke
        $code = $LASTEXITCODE
    } finally {
        Set-Location $prevLoc
    }
    if ($null -eq $code) { Write-Fail "smoke produced no exit code" }
    if ($code -ne 0) {
        Write-Fail ("smoke exit {0} (wrong kit first must still run the compile kit)" -f $code)
    }
} finally {
    $env:PATH = $oldPath
    if ($null -eq $oldPlat) { Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue } else { $env:QT_QPA_PLATFORM = $oldPlat }
    if ($null -eq $oldCons) { Remove-Item Env:QT_ASSUME_STDERR_HAS_CONSOLE -ErrorAction SilentlyContinue } else { $env:QT_ASSUME_STDERR_HAS_CONSOLE = $oldCons }
    if ($null -eq $oldForce) { Remove-Item Env:QT_FORCE_STDERR_LOGGING -ErrorAction SilentlyContinue } else { $env:QT_FORCE_STDERR_LOGGING = $oldForce }
}

Write-Host ("PASS qt-runtime  prefix {0}  Qt6Core {1}  Qt6Qml {2}" -f $confPrefix, $kitCoreVer, $kitQmlVer)
exit 0
