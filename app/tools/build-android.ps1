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
# androiddeployqt may spawn gradle. The pin must be visible even then.
$env:ORG_GRADLE_PROJECT_tpOnnxRuntimeVersion = $ortVersion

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
    "-DQT_NO_GLOBAL_APK_TARGET_PART_OF_ALL=ON",
    ("-DTP_ORT_INCLUDE={0}" -f $ortInclude)
)

# ALL copies the .so into android-build/libs. apk_all is off, so gradle waits.
Invoke-Step -Name "cmake build" -File $CMake -ArgList @(
    "--build", $BuildDir
)

$deployJsons = @(Get-ChildItem -LiteralPath $BuildDir -Recurse -Filter "android-*-deployment-settings.json")
$preferred = @($deployJsons | Where-Object { $_.Name -like "*TripPlannerApp*" })
if ($preferred.Count -ge 1) {
    $deployJson = $preferred[0]
} elseif ($deployJsons.Count -ge 1) {
    $deployJson = $deployJsons[0]
} else {
    $deployJson = $null
}
if (-not $deployJson) {
    Write-Fail "android deployment settings json missing"
}

# CMake copies the .so into <json-dir>/android-build/libs. A second
# android-build at $BuildDir never receives it, so androiddeployqt exits 2.
$androidBuild = Join-Path $deployJson.DirectoryName "android-build"

# Full deploy writes gradle.properties. Env var covers its nested gradle.
# We still pass -P ourselves so the pin is an explicit gradle argument.
Invoke-Step -Name "androiddeployqt" -File $androiddeployqt -ArgList @(
    "--input", $deployJson.FullName,
    "--output", $androidBuild,
    "--release",
    "--jdk", $JavaHome,
    "--verbose"
)

# Drop plugins the phone never loads. androiddeployqt still copies every
# Quick Controls style and QtTest because the QML import scan is broad;
# Basic is forced in main.cpp on Android. CLIP weights are omitted at
# CMake configure (ANDROID), not here.
$libAbi = Join-Path $androidBuild "libs\arm64-v8a"
if (Test-Path -LiteralPath $libAbi) {
    $stripPatterns = @(
        "*Test*",
        "*FluentWinUI3*",
        "*fluentwinui3*",
        "*Controls2Material*",
        "*Controls2Universal*",
        "*Controls2Fusion*",
        "*Controls2Imagine*",
        "*qtquickcontrols2material*",
        "*qtquickcontrols2universal*",
        "*qtquickcontrols2fusion*",
        "*qtquickcontrols2imagine*",
        "*qtquickcontrols2fluent*"
    )
    $removed = 0
    $bytesFreed = [int64]0
    Get-ChildItem -LiteralPath $libAbi -File | ForEach-Object {
        $name = $_.Name
        foreach ($pat in $stripPatterns) {
            if ($name -like $pat) {
                $bytesFreed += $_.Length
                Remove-Item -LiteralPath $_.FullName -Force
                $removed++
                break
            }
        }
    }
    Write-Host ("stripped {0} unused native libs ({1:N0} bytes) from {2}" -f $removed, $bytesFreed, $libAbi)
}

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

    # Shrink gates: CLIP stays out of the phone APK; QtTest / unused Controls
    # styles were deleted from libs/ before gradle packaged.
    # OnnxScreenBackend.cpp keeps an ASCII filename literal even when the
    # weights are absent - only Qt RCC stores the alias as UTF-16, so that is
    # the embedding signal.
    $clipRcc = $false
    $appSoUncomp = [int64]0
    $clipNeedleU16 = [System.Text.Encoding]::Unicode.GetBytes("clip_vision_int8.onnx")
    foreach ($entry in $zip.Entries) {
        $path = $entry.FullName.Replace("\", "/")
        if ($path -notmatch 'libTripPlannerApp.*\.so$') { continue }
        $appSoUncomp = [int64]$entry.Length
        $stream = $entry.Open()
        try {
            $ms = New-Object System.IO.MemoryStream
            $stream.CopyTo($ms)
            $bytes = $ms.ToArray()
            for ($i = 0; $i -le ($bytes.Length - $clipNeedleU16.Length); $i++) {
                $ok = $true
                for ($j = 0; $j -lt $clipNeedleU16.Length; $j++) {
                    if ($bytes[$i + $j] -ne $clipNeedleU16[$j]) { $ok = $false; break }
                }
                if ($ok) { $clipRcc = $true; break }
            }
        } finally {
            $stream.Dispose()
        }
    }
    if ($clipRcc) {
        Write-Fail "clip_vision_int8.onnx is RCC-embedded in libTripPlannerApp (Android must omit it)"
    }
    # With CLIP omitted, app .so should be ~sface(37)+code, not the old ~133 MiB.
    if ($appSoUncomp -ge 80MB) {
        Write-Fail ("libTripPlannerApp still {0:N0} bytes uncompressed (CLIP likely still embedded)" -f $appSoUncomp)
    }

    $banned = @($entryNames | Where-Object {
        $_ -match 'libQt6Test' -or
        $_ -match 'libQt6QuickTest' -or
        $_ -match 'FluentWinUI3' -or
        $_ -match 'Controls2Material' -or
        $_ -match 'Controls2Universal' -or
        $_ -match 'Controls2Fusion' -or
        $_ -match 'Controls2Imagine'
    })
    if ($banned.Count -gt 0) {
        Write-Fail ("banned native libs still in package: {0}" -f ($banned -join ", "))
    }

    # 0.6.7-0.6.9 were ~148 MiB. After CLIP omit + style strip, stay under 100 MiB.
    $maxApk = 100MB
    if ($pkgSize -ge $maxApk) {
        Write-Fail ("package {0:N0} bytes exceeds shrink budget {1:N0}" -f $pkgSize, $maxApk)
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
    "android.permission.ACCESS_NETWORK_STATE",
    "android.permission.REQUEST_INSTALL_PACKAGES"
)
foreach ($perm in $perms) {
    $needle = "name='{0}'" -f $perm
    if ($badgingText -notlike ("*{0}*" -f $needle)) {
        Write-Fail ("manifest missing {0}" -f $perm)
    }
}

Write-Host ("PASS  stage 1  abi arm64-v8a  package {0} bytes  onnxruntime lib present  models 3/3  manifest ok" -f $pkgSize)

# Stage 2: sign package and optionally deploy to device.
# Reads TP_ANDROID_SERIAL to determine if on-device deployment runs.
$serial = [string]$env:TP_ANDROID_SERIAL
$serial = $serial.Trim()

function Write-Fail2([string]$msg) {
    Write-Host ("FAIL  stage 2  {0}" -f $msg)
    exit 1
}

# API 37 refuses a package with no certificate.
$btDir = Split-Path -Parent $aapt2
$apksigner = Join-Path $btDir "apksigner.bat"
$zipalign = Join-Path $btDir "zipalign.exe"
if (-not (Test-Path -LiteralPath $apksigner)) {
    Write-Fail2 ("missing {0}" -f $apksigner)
}
if (-not (Test-Path -LiteralPath $zipalign)) {
    Write-Fail2 ("missing {0}" -f $zipalign)
}

$keystoreDir = Join-Path $env:USERPROFILE ".android"
$keystore = Join-Path $keystoreDir "debug.keystore"
if (-not (Test-Path -LiteralPath $keystore)) {
    if (-not (Test-Path -LiteralPath $keystoreDir)) {
        New-Item -ItemType Directory -Path $keystoreDir | Out-Null
    }
    $keytool = Join-Path $JavaHome "bin\keytool.exe"
    if (-not (Test-Path -LiteralPath $keytool)) {
        Write-Fail2 ("missing {0}" -f $keytool)
    }
    $prevKt = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & $keytool -genkeypair -keystore $keystore -storepass android -alias androiddebugkey -keypass android -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
    $ktCode = $LASTEXITCODE
    $ErrorActionPreference = $prevKt
    if ($ktCode -ne 0) {
        Write-Fail2 ("keytool exited {0}" -f $ktCode)
    }
}

$alignedPkg = Join-Path $BuildDir "app-aligned.apk"
$signedPkg = Join-Path $BuildDir "app-release-signed.apk"

$prevAlign = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $zipalign -f -p 4 $pkg.FullName $alignedPkg
$alignCode = $LASTEXITCODE
$ErrorActionPreference = $prevAlign
if ($alignCode -ne 0) {
    Write-Fail2 ("zipalign exited {0}" -f $alignCode)
}

$prevSign = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $apksigner sign --ks $keystore --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --out $signedPkg $alignedPkg
$signCode = $LASTEXITCODE
$ErrorActionPreference = $prevSign
if ($signCode -ne 0) {
    Write-Fail2 ("apksigner sign exited {0}" -f $signCode)
}

$prevVer = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $apksigner verify $signedPkg
$verCode = $LASTEXITCODE
$ErrorActionPreference = $prevVer
if ($verCode -ne 0) {
    Write-Fail2 ("apksigner verify exited {0}" -f $verCode)
}

# Stage 2 install needs a connected phone.
if (-not $serial) {
    exit 0
}

$adb = Join-Path $SdkRoot "platform-tools\adb.exe"
if (-not (Test-Path -LiteralPath $adb)) {
    Write-Fail2 ("missing {0}" -f $adb)
}

$prevAdb = $ErrorActionPreference
$ErrorActionPreference = "Continue"

function Invoke-Adb {
    param([string[]]$ArgList)
    $out = & $adb -s $serial @ArgList 2>&1 | ForEach-Object { $_.ToString() }
    $script:AdbCode = $LASTEXITCODE
    return ($out -join "`n")
}

# A daemon banner is not an ABI.
function Select-AdbPropLine {
    param(
        [string]$Text,
        [string]$Kind
    )
    $lines = $Text -split "[\r\n]+"
    foreach ($raw in $lines) {
        $t = $raw.Trim()
        if (-not $t) { continue }
        if ($t -like "*daemon*") { continue }
        if ($Kind -eq "abi") {
            if ($t -eq "arm64-v8a" -or $t -eq "x86_64" -or $t -eq "x86" -or $t -eq "armeabi-v7a") {
                return $t
            }
            continue
        }
        if ($Kind -eq "api") {
            if ($t -match '^\d+$') { return $t }
            continue
        }
        return $t
    }
    return ""
}

Invoke-Adb -ArgList @("start-server") | Out-Null

$abiText = Invoke-Adb -ArgList @("shell", "getprop", "ro.product.cpu.abi")
if ($script:AdbCode -ne 0) {
    $ErrorActionPreference = $prevAdb
    Write-Fail2 ("getprop abi exited {0}" -f $script:AdbCode)
}
$modelText = Invoke-Adb -ArgList @("shell", "getprop", "ro.product.model")
$apiText = Invoke-Adb -ArgList @("shell", "getprop", "ro.build.version.sdk")
$ErrorActionPreference = $prevAdb

$abi = Select-AdbPropLine -Text $abiText -Kind "abi"
$model = Select-AdbPropLine -Text $modelText -Kind "model"
if (-not $model) { $model = "unknown" }
$api = Select-AdbPropLine -Text $apiText -Kind "api"
if (-not $api) { $api = "unknown" }

if ($abi -ne "arm64-v8a") {
    if (-not $abi) { $abi = "unknown" }
    Write-Host ("PARTIAL  stage 2  abi {0}  device {1} api {2}" -f $abi, $model, $api)
    exit 1
}

$ErrorActionPreference = "Continue"
$installOut = Invoke-Adb -ArgList @("install", "-r", $signedPkg)
if ($script:AdbCode -ne 0) {
    $ErrorActionPreference = $prevAdb
    Write-Fail2 ("install exited {0}: {1}" -f $script:AdbCode, $installOut)
}
Invoke-Adb -ArgList @("shell", "am", "force-stop", "com.kelbyvp.tripplanner") | Out-Null
Invoke-Adb -ArgList @("logcat", "-c") | Out-Null
$startOut = Invoke-Adb -ArgList @(
    "shell", "am", "start", "-W",
    "-n", "com.kelbyvp.tripplanner/org.qtproject.qt.android.bindings.QtActivity"
)
if ($script:AdbCode -ne 0) {
    $ErrorActionPreference = $prevAdb
    Write-Fail2 ("am start exited {0}: {1}" -f $script:AdbCode, $startOut)
}

$deadline = (Get-Date).AddSeconds(45)
$log = ""
$probeOk = $false
$probeFail = $false
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 2
    $log = Invoke-Adb -ArgList @("logcat", "-d")
    if ($log -match "TP_FACE_PROBE FAIL") {
        $probeFail = $true
        break
    }
    if ($log -match "qt loaded" -and $log -match "yunet faces 1(?!\d)" -and $log -match "sface dim 128(?!\d)") {
        $probeOk = $true
        break
    }
}
$ErrorActionPreference = $prevAdb

if ($probeFail) {
    Write-Fail2 "probe failed closed"
}
if (-not $probeOk) {
    Write-Fail2 "probe line missing"
}
if ($log -notmatch "qt loaded") {
    Write-Fail2 "qt loaded missing"
}
if ($log -notmatch "onnxruntime\s+(\S+)") {
    Write-Fail2 "onnxruntime version missing"
}
$resolved = [string]$Matches[1]
$resolved = $resolved.Trim()
if ($resolved -ne $ortVersion) {
    Write-Fail2 ("onnxruntime {0} != pin {1}" -f $resolved, $ortVersion)
}
if ($log -notmatch "yunet faces 1(?!\d)") {
    Write-Fail2 "yunet faces is not 1"
}
if ($log -notmatch "sface dim 128(?!\d)") {
    Write-Fail2 "sface dim is not 128"
}

Write-Host ("PASS  stage 2  device {0} api {1}  qt loaded  onnxruntime {2}  yunet faces 1  sface dim 128" -f `
    $model, $api, $resolved)
exit 0
