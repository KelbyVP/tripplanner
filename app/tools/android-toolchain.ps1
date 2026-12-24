# ASCII only. Windows PowerShell 5.1.
# Pin, SDK paths, and ORT headers. One Write-Fail for both stages.
$global:FailStage = "1"

function Write-Fail([string]$msg) {
    Write-Host ("FAIL  stage {0}  {1}" -f $global:FailStage, $msg)
    exit 1
}

function Invoke-Step {
    param(
        [Parameter(Mandatory = $true)][string]$Name,
        [Parameter(Mandatory = $true)][string]$File,
        [string[]]$ArgList = @(),
        [string]$WorkDir = "",
        [switch]$Capture
    )
    Write-Host ("STEP  {0}" -f $Name)
    if (-not (Test-Path -LiteralPath $File)) {
        Write-Fail ("{0}: missing {1}" -f $Name, $File)
    }
    $prev = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $captured = $null
    if ($WorkDir) {
        Push-Location -LiteralPath $WorkDir
        try {
            if ($Capture) {
                $captured = & $File @ArgList 2>&1 | ForEach-Object { $_.ToString() }
            } else {
                & $File @ArgList
            }
        } finally {
            Pop-Location
        }
    } else {
        if ($Capture) {
            $captured = & $File @ArgList 2>&1 | ForEach-Object { $_.ToString() }
        } else {
            & $File @ArgList
        }
    }
    $code = $LASTEXITCODE
    $ErrorActionPreference = $prev
    if ($code -ne 0) {
        Write-Fail ("{0} exited {1}" -f $Name, $code)
    }
    if ($Capture) {
        return (@($captured) -join "`n")
    }
}

$stageLib = Join-Path $PSScriptRoot "publish-stage.ps1"
if (-not (Test-Path -LiteralPath $stageLib)) {
    Write-Fail ("missing {0}" -f $stageLib)
}
. $stageLib

if (-not $ClientRoot) {
    $ClientRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
}
$ClientRoot = [System.IO.Path]::GetFullPath($ClientRoot)

$cmakeLists = Join-Path $ClientRoot "app\CMakeLists.txt"
if (-not (Test-Path -LiteralPath $cmakeLists)) {
    Write-Fail ("missing CMakeLists.txt at {0}" -f $cmakeLists)
}

$cmakeText = Get-Content -LiteralPath $cmakeLists -Raw
# One regex. The pin lives only in CMake.
if ($cmakeText -notmatch 'set\(TP_ONNXRUNTIME_VERSION\s+"([^"]+)"\)') {
    Write-Fail "TP_ONNXRUNTIME_VERSION pin is missing"
}
$ortVersion = [string]$Matches[1]
$ortVersion = $ortVersion.Trim()
if (-not $ortVersion) {
    Write-Fail "TP_ONNXRUNTIME_VERSION pin is empty"
}

if (-not $BuildDir) {
    $BuildDir = Join-Path $ClientRoot "_work/build-android-arm64"
}
if (-not $SdkRoot) {
    if ($env:ANDROID_SDK_ROOT) { $SdkRoot = $env:ANDROID_SDK_ROOT }
    else { $SdkRoot = Join-Path $env:LOCALAPPDATA "Android\Sdk" }
}
if (-not $NdkRoot) {
    if ($env:ANDROID_NDK_ROOT) { $NdkRoot = $env:ANDROID_NDK_ROOT }
    else { $NdkRoot = Join-Path $SdkRoot "ndk\28.2.13676358" }
}

$toolchain = Join-Path $QtAndroid "lib\cmake\Qt6\qt.toolchain.cmake"
$androiddeployqt = Join-Path $QtHost "bin\androiddeployqt.exe"

foreach ($dir in @($QtAndroid, $QtHost, $SdkRoot, $NdkRoot, $JavaHome)) {
    if (-not (Test-Path -LiteralPath $dir)) {
        Write-Fail ("missing directory {0}" -f $dir)
    }
}
foreach ($file in @($toolchain, $androiddeployqt, $CMake, $Ninja)) {
    if (-not (Test-Path -LiteralPath $file)) {
        Write-Fail ("missing file {0}" -f $file)
    }
}

$env:ANDROID_SDK_ROOT = $SdkRoot
$env:ANDROID_NDK_ROOT = $NdkRoot
$env:JAVA_HOME = $JavaHome
# androiddeployqt may spawn gradle. The pin must be visible even then, and
# disabling the 3-hour Gradle daemon keeps redirected publish runs from hanging.
$env:ORG_GRADLE_PROJECT_tpOnnxRuntimeVersion = $ortVersion
$env:GRADLE_OPTS = "-Dorg.gradle.daemon=false"

if (-not (Test-Path -LiteralPath $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir | Out-Null
}

# Headers must exist before the configure step. CMake does not download.
function Resolve-OrtHeaders {
    $cacheRoot = Join-Path $env:LOCALAPPDATA "TripPlanner\ort-cache"
    $headerDir = Join-Path $cacheRoot ("headers-" + $ortVersion)
    $marker = Join-Path $headerDir "onnxruntime_cxx_api.h"
    if (Test-Path -LiteralPath $marker) {
        return $headerDir
    }

    $aar = $null
    $gradleOrt = Join-Path $env:USERPROFILE ".gradle\caches\modules-2\files-2.1\com.microsoft.onnxruntime\onnxruntime-android"
    if (Test-Path -LiteralPath $gradleOrt) {
        $found = @(Get-ChildItem -LiteralPath $gradleOrt -Recurse -Filter "*.aar" -ErrorAction SilentlyContinue)
        foreach ($f in $found) {
            if ($f.FullName.IndexOf($ortVersion) -ge 0) {
                $aar = $f.FullName
                break
            }
        }
    }

    if (-not $aar) {
        if (-not (Test-Path -LiteralPath $cacheRoot)) {
            New-Item -ItemType Directory -Path $cacheRoot | Out-Null
        }
        $dlDir = Join-Path $cacheRoot ("aar-" + $ortVersion)
        if (-not (Test-Path -LiteralPath $dlDir)) {
            New-Item -ItemType Directory -Path $dlDir | Out-Null
        }
        $aar = Join-Path $dlDir ("onnxruntime-android-" + $ortVersion + ".aar")
        if (-not (Test-Path -LiteralPath $aar)) {
            $rel = "repo1.maven.org/maven2/com/microsoft/onnxruntime/onnxruntime-android/{0}/onnxruntime-android-{0}.aar" -f $ortVersion
            $uri = "https://" + $rel
            $prevTls = [Net.ServicePointManager]::SecurityProtocol
            try {
                [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
                Invoke-WebRequest -Uri $uri -OutFile $aar -UseBasicParsing
            } catch {
                Write-Fail ("ORT headers: cannot resolve pin {0}: {1}" -f $ortVersion, $_.Exception.Message)
            } finally {
                [Net.ServicePointManager]::SecurityProtocol = $prevTls
            }
        }
    }

    if (-not (Test-Path -LiteralPath $headerDir)) {
        New-Item -ItemType Directory -Path $headerDir | Out-Null
    }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [System.IO.Compression.ZipFile]::OpenRead($aar)
    try {
        foreach ($entry in $zip.Entries) {
            $name = $entry.FullName.Replace("\", "/")
            if ($name -like "headers/*.h") {
                $out = Join-Path $headerDir $entry.Name
                $src = $entry.Open()
                $dst = [System.IO.File]::Create($out)
                try {
                    $src.CopyTo($dst)
                } finally {
                    $dst.Dispose()
                    $src.Dispose()
                }
            }
        }
    } finally {
        $zip.Dispose()
    }
    if (-not (Test-Path -LiteralPath $marker)) {
        Write-Fail ("ORT headers missing after extract for pin {0}" -f $ortVersion)
    }
    return $headerDir
}

$ortInclude = Resolve-OrtHeaders
