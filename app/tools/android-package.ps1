# ASCII only. Windows PowerShell 5.1.
# Configure, package, and check the archive. Does not sign or install.
Invoke-Step -Name "cmake configure" -File $CMake -ArgList @(
    "-S", $ClientRoot,
    "-B", $BuildDir,
    "-G", "Ninja",
    ("-DCMAKE_TOOLCHAIN_FILE={0}" -f $toolchain),
    ("-DQT_HOST_PATH={0}" -f $QtHost),
    ("-DQT_HOST_PATH_CMAKE_DIR={0}" -f (Join-Path $QtHost "lib\cmake")),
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

# Do NOT delete style / QtTest .so files after androiddeployqt. QtLoader on
# Android loads every native lib named in the deployment list; removing the
# file while leaving the name in that list is a hard fatal
# ("Loading Qt native libraries failed") before QML starts - that was 0.6.10.
# Size win stays with CLIP omit at CMake configure (ANDROID).

$gradlew = Join-Path $androidBuild "gradlew.bat"
if (-not (Test-Path -LiteralPath $gradlew)) {
    Write-Fail "gradlew.bat missing after androiddeployqt"
}

# QtLoader dlopens every qt_libs name before main. This app forces the Basic
# style. The other styles and Qt Test stay out of that list and out of the
# package. Removing the file while leaving the name was the 0.6.10 fatal.
$libsXml = Join-Path $androidBuild "res\values\libs.xml"
$dropLibs = @(
    "Qt6QuickControls2Fusion",
    "Qt6QuickControls2Imagine",
    "Qt6QuickControls2Material",
    "Qt6QuickControls2Universal",
    "Qt6QuickControls2FluentWinUI3",
    "Qt6Test_arm64-v8a",
    "Qt6QuickTest_arm64-v8a"
)
if (Test-Path -LiteralPath $libsXml) {
    $kept = New-Object System.Collections.Generic.List[string]
    foreach ($line in [System.IO.File]::ReadAllLines($libsXml)) {
        $skip = $false
        foreach ($needle in $dropLibs) {
            if ($line.Contains($needle)) { $skip = $true }
        }
        if (-not $skip) { [void]$kept.Add($line) }
    }
    $joined = [string]::Join("`n", $kept.ToArray()) + "`n"
    if ($joined -notlike "*Qt6QuickControls2Basic_arm64-v8a*") {
        Write-Fail "libs.xml lost the Basic style"
    }
    $utf8 = New-Object System.Text.UTF8Encoding $false
    [System.IO.File]::WriteAllText($libsXml, $joined, $utf8)
    $libDir = Join-Path $androidBuild "libs\arm64-v8a"
    if (Test-Path -LiteralPath $libDir) {
        Get-ChildItem -LiteralPath $libDir -Filter *.so | ForEach-Object {
            foreach ($needle in $dropLibs) {
                if ($_.Name.Contains($needle)) {
                    Remove-Item -LiteralPath $_.FullName -Force
                }
            }
        }
    }
}

Invoke-Step -Name "gradle assembleRelease" -File $gradlew -WorkDir $androidBuild -ArgList @(
    "--no-daemon",
    "assembleRelease",
    ("-PtpOnnxRuntimeVersion={0}" -f $ortVersion)
)

# Gradle always writes this name. Do not recurse android-build for it.
$pkgPath = Join-Path $androidBuild "build\outputs\apk\release\android-build-release-unsigned.apk"
if (-not (Test-Path -LiteralPath $pkgPath)) {
    Write-Fail ("no apk at {0}" -f $pkgPath)
}
$pkg = Get-Item -LiteralPath $pkgPath
$pkgSize = [int64]$pkg.Length
if ($pkgSize -lt 1) {
    Write-Fail ("package is empty: {0}" -f $pkg.FullName)
}
Write-Output ("PACKAGE {0} bytes {1}" -f $pkg.FullName, $pkgSize)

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
    # Scan the zip entry in chunks. Do not copy the .so into three strings.
    $needles = @(
        @{ Name = "yunet.onnx"; Encodings = @("ascii", "utf16le", "utf16be") },
        @{ Name = "sface.onnx"; Encodings = @("ascii", "utf16le", "utf16be") },
        @{ Name = "ocec.onnx"; Encodings = @("ascii", "utf16le", "utf16be") }
    )
    $found = @{
        "yunet.onnx" = $false
        "sface.onnx" = $false
        "ocec.onnx" = $false
    }
    foreach ($n in $needles) {
        $named = $entryNames | Where-Object { $_ -like ("*{0}" -f $n.Name) }
        if ($named) { $found[$n.Name] = $true }
    }
    $clipRcc = $false
    $appSoUncomp = [int64]0
    foreach ($entry in $zip.Entries) {
        $path = $entry.FullName.Replace("\", "/")
        $isRcc = $path -match '\.rcc$'
        $isAppSo = $path -match 'libTripPlannerApp.*\.so$'
        if (-not $isRcc -and -not $isAppSo) { continue }
        if ($isAppSo) { $appSoUncomp = [int64]$entry.Length }
        $specs = @()
        foreach ($n in $needles) {
            if (-not $found[$n.Name]) { $specs += $n }
        }
        if ($isAppSo) {
            $specs += @{ Name = "clip_vision_int8.onnx"; Encodings = @("utf16le") }
        }
        if ($specs.Count -lt 1) { continue }
        $stream = $entry.Open()
        try {
            $hit = Find-StreamNeedles -Stream $stream -Specs $specs
            foreach ($n in $needles) {
                if ($hit[$n.Name]) { $found[$n.Name] = $true }
            }
            if ($isAppSo -and $hit["clip_vision_int8.onnx"]) { $clipRcc = $true }
        } finally {
            $stream.Dispose()
        }
    }
    foreach ($n in $needles) {
        if (-not $found[$n.Name]) {
            Write-Fail ("{0} missing from package" -f $n.Name)
        }
    }

    # Shrink gates: CLIP stays out of the phone APK. Do not ban style plugins -
    # QtLoader requires every .so named in the deployment list (0.6.10 fatal).
    # OnnxScreenBackend.cpp keeps an ASCII filename literal even when the
    # weights are absent - only Qt RCC stores the alias as UTF-16, so that is
    # the embedding signal. The clip needle above is utf16le only for that reason.
    if ($clipRcc) {
        Write-Fail "clip_vision_int8.onnx is RCC-embedded in libTripPlannerApp (Android must omit it)"
    }
    # With CLIP omitted, app .so should be ~sface(37)+code, not the old ~133 MiB.
    if ($appSoUncomp -ge 80MB) {
        Write-Fail ("libTripPlannerApp still {0:N0} bytes uncompressed (CLIP likely still embedded)" -f $appSoUncomp)
    }

    # Stored natives are mapped from the APK. A deflated .so forces the
    # loader to extract and relocate it, which is the multi-second open.
    $compressedSo = 0
    foreach ($entry in $zip.Entries) {
        $soPath = $entry.FullName.Replace("\", "/")
        if ($soPath -like "lib/*/*.so" -and $entry.CompressedLength -ne $entry.Length) {
            $compressedSo++
        }
    }
    if ($compressedSo -gt 0) {
        Write-Fail ("{0} native libraries are compressed; the loader cannot mmap them" -f $compressedSo)
    }

    # Uncompressed arm64 libraries are about 144 MiB before alignment padding.
    # CLIP coming back still fails the libTripPlannerApp gate above.
    $maxApk = 190MB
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

$badgingText = Invoke-Step -Name "aapt2 dump badging" -File $aapt2 -ArgList @("dump", "badging", $pkg.FullName) -Capture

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
    "android.permission.REQUEST_INSTALL_PACKAGES",
    "android.permission.ACCESS_FINE_LOCATION",
    "android.permission.ACCESS_COARSE_LOCATION"
)
foreach ($perm in $perms) {
    $needle = "name='{0}'" -f $perm
    if ($badgingText -notlike ("*{0}*" -f $needle)) {
        Write-Fail ("manifest missing {0}" -f $perm)
    }
}

Write-Host ("PASS  stage 1  abi arm64-v8a  package {0} bytes  onnxruntime lib present  models 3/3  manifest ok" -f $pkgSize)
