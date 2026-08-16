# ASCII only. Windows PowerShell 5.1.
# Stage 1: configure, build, package, then assert the archive. Never install.
param(
    [string]$ClientRoot = "",
    [string]$BuildDir = "",
    [string]$QtAndroid = "C:\Qt\6.11.1\android_arm64_v8a",
    [string]$QtHost = "C:\Qt\6.11.1\msvc2022_64",
    [string]$CMake = "C:\Program Files\CMake\bin\cmake.exe",
    [string]$Ninja = "C:\Qt\Tools\Ninja\ninja.exe",
    [string]$JavaHome = "C:\Program Files\Eclipse Adoptium\jdk-17.0.17.10-hotspot",
    [string]$SdkRoot = "",
    [string]$NdkRoot = ""
)

$ErrorActionPreference = "Stop"

function Write-Fail([string]$msg) {
    Write-Host ("FAIL  stage 1  {0}" -f $msg)
    exit 1
}

function Invoke-Step {
    param(
        [Parameter(Mandatory = $true)][string]$Name,
        [Parameter(Mandatory = $true)][string]$File,
        [string[]]$ArgList = @(),
        [string]$WorkDir = ""
    )
    Write-Host ("STEP  {0}" -f $Name)
    if (-not (Test-Path -LiteralPath $File)) {
        Write-Fail ("{0}: missing {1}" -f $Name, $File)
    }
    $prev = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    if ($WorkDir) {
        Push-Location -LiteralPath $WorkDir
        try {
            & $File @ArgList
        } finally {
            Pop-Location
        }
    } else {
        & $File @ArgList
    }
    $code = $LASTEXITCODE
    $ErrorActionPreference = $prev
    if ($code -ne 0) {
        Write-Fail ("{0} exited {1}" -f $Name, $code)
    }
}

if (-not $ClientRoot) {
    $ClientRoot = Split-Path -Parent $PSScriptRoot
}
$ClientRoot = [System.IO.Path]::GetFullPath($ClientRoot)

$cmakeLists = Join-Path $ClientRoot "CMakeLists.txt"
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
    $BuildDir = Join-Path $ClientRoot "build-android-arm64"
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
# androiddeployqt may spawn gradle. The pin must be visible even then.
$env:ORG_GRADLE_PROJECT_tpOnnxRuntimeVersion = $ortVersion

if (-not (Test-Path -LiteralPath $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir | Out-Null
}

Invoke-Step -Name "cmake configure" -File $CMake -ArgList @(
    "-S", $ClientRoot,
    "-B", $BuildDir,
    "-G", "Ninja",
    ("-DCMAKE_TOOLCHAIN_FILE={0}" -f $toolchain),
    ("-DQT_HOST_PATH={0}" -f $QtHost),
    "-DCMAKE_BUILD_TYPE=Release",
    "-DTP_BUILD_TESTS=OFF",
    ("-DANDROID_SDK_ROOT={0}" -f $SdkRoot),
    ("-DANDROID_NDK_ROOT={0}" -f $NdkRoot),
    ("-DCMAKE_MAKE_PROGRAM={0}" -f $Ninja),
    "-DQT_NO_GLOBAL_APK_TARGET_PART_OF_ALL=ON"
)

# ALL copies the .so into android-build/libs. apk_all is off, so gradle waits.
Invoke-Step -Name "cmake build" -File $CMake -ArgList @(
    "--build", $BuildDir
)

$deployJson = Get-ChildItem -LiteralPath $BuildDir -Filter "android-*-deployment-settings.json" |
    Select-Object -First 1
if (-not $deployJson) {
    Write-Fail "android deployment settings json missing"
}

$androidBuild = Join-Path $BuildDir "android-build"

# Full deploy writes gradle.properties. Env var covers its nested gradle.
# We still pass -P ourselves so the pin is an explicit gradle argument.
Invoke-Step -Name "androiddeployqt" -File $androiddeployqt -ArgList @(
    "--input", $deployJson.FullName,
    "--output", $androidBuild,
    "--release",
    "--jdk", $JavaHome,
    "--verbose"
)

$gradlew = Join-Path $androidBuild "gradlew.bat"
if (-not (Test-Path -LiteralPath $gradlew)) {
    Write-Fail "gradlew.bat missing after androiddeployqt"
}

Invoke-Step -Name "gradle assembleRelease" -File $gradlew -WorkDir $androidBuild -ArgList @(
    "--no-daemon",
    "assembleRelease",
    ("-PtpOnnxRuntimeVersion={0}" -f $ortVersion)
)

$apks = @(Get-ChildItem -LiteralPath $androidBuild -Recurse -Filter *.apk | Where-Object {
    $_.FullName -match '\\outputs\\apk\\'
})
if ($apks.Count -lt 1) {
    Write-Fail "no apk under outputs/apk"
}
$pkg = $apks | Sort-Object Length -Descending | Select-Object -First 1
$pkgSize = [int64]$pkg.Length
if ($pkgSize -lt 1) {
    Write-Fail ("package is empty: {0}" -f $pkg.FullName)
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead($pkg.FullName)
$entryNames = @()
try {
    $entryNames = @($zip.Entries | ForEach-Object { $_.FullName.Replace("\", "/") })
    $ortLib = $entryNames | Where-Object {
        $_ -eq "lib/arm64-v8a/libonnxruntime.so"
    }
    if (-not $ortLib) {
        Write-Fail "lib/arm64-v8a/libonnxruntime.so missing from package"
    }

    # Qt rcc embeds the models in libTripPlannerApp. Aliases are UTF-16.
    $needles = @("yunet.onnx", "sface.onnx", "ocec.onnx")
    $found = @{}
    foreach ($n in $needles) { $found[$n] = $false }
    foreach ($n in $needles) {
        $named = $entryNames | Where-Object { $_ -like ("*{0}" -f $n) }
        if ($named) { $found[$n] = $true }
    }
    if ($found.Values -contains $false) {
        foreach ($entry in $zip.Entries) {
            $path = $entry.FullName.Replace("\", "/")
            $isRcc = $path -match '\.rcc$'
            $isAppSo = $path -match 'libTripPlannerApp.*\.so$'
            if (-not $isRcc -and -not $isAppSo) { continue }
            $stream = $entry.Open()
            try {
                $ms = New-Object System.IO.MemoryStream
                $stream.CopyTo($ms)
                $bytes = $ms.ToArray()
                $ascii = [System.Text.Encoding]::ASCII.GetString($bytes)
                $utf16le = [System.Text.Encoding]::Unicode.GetString($bytes)
                $utf16be = [System.Text.Encoding]::BigEndianUnicode.GetString($bytes)
                foreach ($n in $needles) {
                    if ($found[$n]) { continue }
                    if ($ascii.Contains($n) -or $utf16le.Contains($n) -or $utf16be.Contains($n)) {
                        $found[$n] = $true
                    }
                }
            } finally {
                $stream.Dispose()
            }
            if ($found.Values -notcontains $false) { break }
        }
    }
    foreach ($n in $needles) {
        if (-not $found[$n]) {
            Write-Fail ("{0} missing from package" -f $n)
        }
    }
} finally {
    $zip.Dispose()
}

$aapt2 = $null
$btRoot = Join-Path $SdkRoot "build-tools"
if (Test-Path -LiteralPath $btRoot) {
    $dirs = Get-ChildItem -LiteralPath $btRoot -Directory | Sort-Object Name -Descending
    foreach ($d in $dirs) {
        $cand = Join-Path $d.FullName "aapt2.exe"
        if (Test-Path -LiteralPath $cand) {
            $aapt2 = $cand
            break
        }
    }
}
if (-not $aapt2) {
    Write-Fail ("aapt2.exe missing under {0}" -f $btRoot)
}

$prevAapt = $ErrorActionPreference
$ErrorActionPreference = "Continue"
$badging = & $aapt2 dump badging $pkg.FullName 2>&1 | ForEach-Object { $_.ToString() }
$aaptCode = $LASTEXITCODE
$ErrorActionPreference = $prevAapt
if ($aaptCode -ne 0) {
    Write-Fail ("aapt2 dump badging exited {0}" -f $aaptCode)
}
$badgingText = ($badging -join "`n")

if ($badgingText -notmatch "package: name='com\.kelbyvp\.tripplanner'") {
    Write-Fail "package name is not com.kelbyvp.tripplanner"
}
if ($badgingText -notmatch "sdkVersion:'33'" -and $badgingText -notmatch "minSdkVersion:'33'") {
    Write-Fail "min SDK is not 33"
}
if ($badgingText -notmatch "targetSdkVersion:'35'") {
    Write-Fail "target SDK is not 35"
}

$perms = @(
    "android.permission.CAMERA",
    "android.permission.RECORD_AUDIO",
    "android.permission.READ_MEDIA_IMAGES",
    "android.permission.READ_MEDIA_VIDEO",
    "android.permission.READ_MEDIA_VISUAL_USER_SELECTED",
    "android.permission.INTERNET",
    "android.permission.POST_NOTIFICATIONS",
    "android.permission.ACCESS_NETWORK_STATE"
)
foreach ($perm in $perms) {
    $needle = "name='{0}'" -f $perm
    if ($badgingText -notlike ("*{0}*" -f $needle)) {
        Write-Fail ("manifest missing {0}" -f $perm)
    }
}

Write-Host ("PASS  stage 1  abi arm64-v8a  package {0} bytes  onnxruntime lib present  models 3/3  manifest ok" -f $pkgSize)
exit 0
