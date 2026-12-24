# ASCII only. Windows PowerShell 5.1.
# Brief 25 K-8 standalone physical ARM64 Android 13+ device verification script.
# Enforces physical hardware (ro.kernel.qemu != 1), arm64-v8a ABI, API >= 33,
# granular media permission revocation safety, Airplane-Mode offline launch &
# ONNX Runtime inference probe, and Doze idle/wake resilience.
param(
    [string]$Serial = "",
    [string]$ApkPath = "",
    [string]$SdkRoot = "",
    [string]$OrtVersion = "",
    [switch]$SkipInstall
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

function Write-Fail([string]$Message) {
    Write-Host ("FAIL  k8-android-device  {0}" -f $Message)
    exit 1
}

function Select-CleanProp([string]$Text) {
    foreach ($line in ($Text -split "[\r\n]+")) {
        $t = $line.Trim()
        if (-not $t -or $t -like "*daemon*") { continue }
        return $t
    }
    return ""
}

function Invoke-DeviceAdb([string]$AdbExe, [string]$TargetSerial, [string[]]$ArgsList) {
    $prev = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $out = & $AdbExe -s $TargetSerial @ArgsList 2>&1 | ForEach-Object { $_.ToString() }
    $code = $LASTEXITCODE
    $ErrorActionPreference = $prev
    return @{ Code = $code; Text = (@($out) -join "`n") }
}

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

if (-not $OrtVersion) {
    $cmakePath = Join-Path $repoRoot "CMakeLists.txt"
    if (Test-Path -LiteralPath $cmakePath) {
        $cmakeText = Get-Content -LiteralPath $cmakePath -Raw
        if ($cmakeText -match 'set\(TP_ONNXRUNTIME_VERSION\s+"([^"]+)"\)') {
            $OrtVersion = $Matches[1].Trim()
        }
    }
}
if (-not $OrtVersion) {
    Write-Fail "cannot resolve TP_ONNXRUNTIME_VERSION from CMakeLists.txt"
}

if (-not $SdkRoot) {
    $sdkCandidates = @(
        $env:ANDROID_SDK_ROOT,
        $env:ANDROID_HOME,
        "D:\SDKs\Android",
        (Join-Path $env:LOCALAPPDATA "Android\Sdk")
    )
    $SdkRoot = $sdkCandidates | Where-Object { $_ -and (Test-Path -LiteralPath (Join-Path $_ "platform-tools\adb.exe")) } | Select-Object -First 1
}

$adb = if ($SdkRoot) { Join-Path $SdkRoot "platform-tools\adb.exe" } else { "" }
if (-not $adb -or -not (Test-Path -LiteralPath $adb)) {
    $cmd = Get-Command adb -ErrorAction SilentlyContinue
    if ($cmd) { $adb = $cmd.Source }
}
if (-not $adb -or -not (Test-Path -LiteralPath $adb)) {
    Write-Fail "missing adb.exe (pass -SdkRoot or set ANDROID_SDK_ROOT)"
}

if (-not $Serial) { $Serial = [string]$env:TP_ANDROID_SERIAL }
$Serial = $Serial.Trim()

$prevErr = $ErrorActionPreference
$ErrorActionPreference = "Continue"
$devicesOut = & $adb devices 2>&1 | ForEach-Object { $_.ToString() }
$ErrorActionPreference = $prevErr

$attached = @()
foreach ($ln in $devicesOut) {
    if ($ln -match '^(\S+)\s+device$') {
        $attached += $Matches[1]
    }
}
if (-not $Serial) {
    Write-Fail "TP_ANDROID_SERIAL (or -Serial) is required for K-8 physical handset verification"
}
if ($attached -notcontains $Serial) {
    Write-Fail ("serial '{0}' is not attached in 'adb devices' (attached: {1})" -f $Serial, ($attached -join ", "))
}

# 1. Hardware & OS pre-flight assertions (Brief 25 K4, K5)
$abi = Select-CleanProp (Invoke-DeviceAdb $adb $Serial @("shell", "getprop", "ro.product.cpu.abi")).Text
$sdk = Select-CleanProp (Invoke-DeviceAdb $adb $Serial @("shell", "getprop", "ro.build.version.sdk")).Text
$qemu = Select-CleanProp (Invoke-DeviceAdb $adb $Serial @("shell", "getprop", "ro.kernel.qemu")).Text
$model = Select-CleanProp (Invoke-DeviceAdb $adb $Serial @("shell", "getprop", "ro.product.model")).Text
if (-not $model) { $model = "unknown" }

if ($qemu -eq "1") {
    Write-Host ("PARTIAL  k8-android-device  emulator (ro.kernel.qemu=1) cannot satisfy K-8  device {0}" -f $model)
    exit 1
}
if ($abi -ne "arm64-v8a") {
    Write-Host ("PARTIAL  k8-android-device  abi {0} != arm64-v8a  device {1}" -f $abi, $model)
    exit 1
}
if ($sdk -notmatch '^\d+$' -or [int]$sdk -lt 33) {
    Write-Fail ("API level '{0}' < 33 (Android 13+ required)" -f $sdk)
}

# 2. Optional APK installation
if (-not $SkipInstall) {
    if (-not $ApkPath) {
        $apkCandidates = @(
            (Join-Path $repoRoot "_work\dist\TripPlanner-release.apk"),
            (Join-Path $repoRoot "_work\build-android-arm64\app-release-signed.apk")
        )
        $ApkPath = $apkCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    }
    if (-not $ApkPath -or -not (Test-Path -LiteralPath $ApkPath)) {
        Write-Fail "no signed APK found; build with app\tools\build-android.ps1 or pass -ApkPath"
    }
    $inst = Invoke-DeviceAdb $adb $Serial @("install", "-r", $ApkPath)
    if ($inst.Code -ne 0) {
        Write-Fail ("adb install failed ({0}): {1}" -f $inst.Code, $inst.Text)
    }
}

$pkg = "com.kelbyvp.tripplanner"
$activity = "com.kelbyvp.tripplanner/org.qtproject.qt.android.bindings.QtActivity"
$priorAirplane = (Invoke-DeviceAdb $adb $Serial @("shell", "cmd", "connectivity", "airplane-mode", "get")).Text.Trim()

try {
    # 3. Runtime permissions & media permission denial safety (Brief 25 K6)
    foreach ($perm in @(
        "android.permission.CAMERA",
        "android.permission.RECORD_AUDIO",
        "android.permission.READ_MEDIA_IMAGES",
        "android.permission.READ_MEDIA_VIDEO",
        "android.permission.POST_NOTIFICATIONS"
    )) {
        Invoke-DeviceAdb $adb $Serial @("shell", "pm", "grant", $pkg, $perm) | Out-Null
    }
    Invoke-DeviceAdb $adb $Serial @("shell", "pm", "revoke", $pkg, "android.permission.READ_MEDIA_IMAGES") | Out-Null

    # 4. Airplane-Mode offline launch, capture readiness, and ONNX Runtime probe (Brief 25 K7, K9)
    Invoke-DeviceAdb $adb $Serial @("shell", "cmd", "connectivity", "airplane-mode", "enable") | Out-Null
    Invoke-DeviceAdb $adb $Serial @("shell", "am", "force-stop", $pkg) | Out-Null
    Invoke-DeviceAdb $adb $Serial @("logcat", "-c") | Out-Null

    $launch = Invoke-DeviceAdb $adb $Serial @("shell", "am", "start", "-W", "-n", $activity)
    if ($launch.Code -ne 0) {
        Write-Fail ("am start failed ({0}): {1}" -f $launch.Code, $launch.Text)
    }

    $deadline = (Get-Date).AddSeconds(45)
    $log = ""
    $probeOk = $false
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 2
        $log = (Invoke-DeviceAdb $adb $Serial @("logcat", "-d")).Text
        if ($log -match "TP_FACE_PROBE FAIL" -or $log -match "FATAL EXCEPTION" -or $log -match "SIGSEGV") {
            Write-Fail "crash or TP_FACE_PROBE FAIL detected during Airplane-Mode launch"
        }
        if ($log -match "qt loaded" -and $log -match "yunet faces 1(?!\d)" -and $log -match "sface dim 128(?!\d)") {
            $probeOk = $true
            break
        }
    }
    if (-not $probeOk) {
        Write-Fail "Airplane-Mode ONNX probe timed out after 45s"
    }
    if ($log -notmatch "onnxruntime\s+(\S+)") {
        Write-Fail "onnxruntime version missing from logcat"
    }
    $seenOrt = $Matches[1].Trim()
    if ($seenOrt -ne $OrtVersion) {
        Write-Fail ("onnxruntime {0} != pinned {1}" -f $seenOrt, $OrtVersion)
    }

    # Re-grant READ_MEDIA_IMAGES after revocation check
    Invoke-DeviceAdb $adb $Serial @("shell", "pm", "grant", $pkg, "android.permission.READ_MEDIA_IMAGES") | Out-Null

    # 5. Doze idle & foreground wake resilience check (Brief 25 K8)
    Invoke-DeviceAdb $adb $Serial @("shell", "input", "keyevent", "KEYCODE_HOME") | Out-Null
    Invoke-DeviceAdb $adb $Serial @("shell", "dumpsys", "battery", "unplug") | Out-Null
    Invoke-DeviceAdb $adb $Serial @("shell", "dumpsys", "deviceidle", "step") | Out-Null
    Invoke-DeviceAdb $adb $Serial @("shell", "dumpsys", "deviceidle", "force-idle") | Out-Null
    $idleState = Select-CleanProp (Invoke-DeviceAdb $adb $Serial @("shell", "dumpsys", "deviceidle", "get")).Text
    Invoke-DeviceAdb $adb $Serial @("shell", "dumpsys", "battery", "reset") | Out-Null

    $resume = Invoke-DeviceAdb $adb $Serial @("shell", "am", "start", "-W", "-n", $activity)
    if ($resume.Code -ne 0) {
        Write-Fail ("resume after Doze failed ({0})" -f $resume.Code)
    }
    Start-Sleep -Seconds 2
    $pidAfter = Select-CleanProp (Invoke-DeviceAdb $adb $Serial @("shell", "pidof", $pkg)).Text
    if (-not $pidAfter) {
        Write-Fail "application process exited during Doze transition"
    }
    $afterLog = (Invoke-DeviceAdb $adb $Serial @("logcat", "-d")).Text
    if ($afterLog -match "FATAL EXCEPTION" -or $afterLog -match "SIGSEGV") {
        Write-Fail "FATAL EXCEPTION or SIGSEGV recorded after Doze wake"
    }

    Write-Host ("PASS  k8-android-device  serial {0}  device {1}  api {2}  airplane-offline  doze {3}  onnxruntime {4}  yunet faces 1  sface dim 128" -f `
        $Serial, $model, $sdk, $idleState, $seenOrt)
} finally {
    Invoke-DeviceAdb $adb $Serial @("shell", "dumpsys", "battery", "reset") | Out-Null
    if ($priorAirplane -notmatch "enabled") {
        Invoke-DeviceAdb $adb $Serial @("shell", "cmd", "connectivity", "airplane-mode", "disable") | Out-Null
    }
}
exit 0
