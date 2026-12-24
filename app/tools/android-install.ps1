# ASCII only. Windows PowerShell 5.1.
# Stage 2 physical ARM64 device install, Airplane-Mode offline ONNX probe,
# and Doze idle verification (Brief 25 K-8).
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
        if ($Kind -eq "api" -or $Kind -eq "qemu") {
            if ($t -match '^\d+$') { return $t }
            continue
        }
        return $t
    }
    return ""
}

function Invoke-Adb {
    param(
        [Parameter(Mandatory = $true)][string]$Adb,
        [Parameter(Mandatory = $true)][string]$Serial,
        [string[]]$ArgList
    )
    $out = & $Adb -s $Serial @ArgList 2>&1 | ForEach-Object { $_.ToString() }
    return @{ Code = $LASTEXITCODE; Text = (@($out) -join "`n") }
}

if ($global:RunAndroidInstall) {
    $adb = Join-Path $SdkRoot "platform-tools\adb.exe"
    if (-not (Test-Path -LiteralPath $adb)) {
        Write-Fail ("missing {0}" -f $adb)
    }

    $prevAdb = $ErrorActionPreference
    $ErrorActionPreference = "Continue"

    Invoke-Adb -Adb $adb -Serial $serial -ArgList @("start-server") | Out-Null

    $abiRun = Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "getprop", "ro.product.cpu.abi")
    if ($abiRun.Code -ne 0) {
        $ErrorActionPreference = $prevAdb
        Write-Fail ("getprop abi exited {0}" -f $abiRun.Code)
    }
    $modelRun = Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "getprop", "ro.product.model")
    $apiRun = Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "getprop", "ro.build.version.sdk")
    $qemuRun = Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "getprop", "ro.kernel.qemu")
    $ErrorActionPreference = $prevAdb

    $abi = Select-AdbPropLine -Text $abiRun.Text -Kind "abi"
    $model = Select-AdbPropLine -Text $modelRun.Text -Kind "model"
    if (-not $model) { $model = "unknown" }
    $api = Select-AdbPropLine -Text $apiRun.Text -Kind "api"
    if (-not $api) { $api = "0" }
    $qemu = Select-AdbPropLine -Text $qemuRun.Text -Kind "qemu"

    if ($qemu -eq "1") {
        Write-Host ("PARTIAL  stage 2  emulator (ro.kernel.qemu=1)  device {0} api {1}" -f $model, $api)
        exit 1
    }
    if ($abi -ne "arm64-v8a") {
        if (-not $abi) { $abi = "unknown" }
        Write-Host ("PARTIAL  stage 2  abi {0}  device {1} api {2}" -f $abi, $model, $api)
        exit 1
    }
    if ([int]$api -lt 33) {
        Write-Fail ("device API {0} is below required API 33 (Android 13+)" -f $api)
    }

    $ErrorActionPreference = "Continue"
    $installRun = Invoke-Adb -Adb $adb -Serial $serial -ArgList @("install", "-r", $signedPkg)
    if ($installRun.Code -ne 0) {
        $ErrorActionPreference = $prevAdb
        Write-Fail ("install exited {0}: {1}" -f $installRun.Code, $installRun.Text)
    }

    $priorAirplane = (Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "cmd", "connectivity", "airplane-mode", "get")).Text.Trim()
    $log = ""
    $probeOk = $false
    $probeFail = $false
    $dozeState = "unknown"
    $resumedPid = ""

    try {
        # Brief 25 K7: Offline ONNX Runtime & model execution in Airplane Mode
        Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "cmd", "connectivity", "airplane-mode", "enable") | Out-Null
        Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "am", "force-stop", "com.kelbyvp.tripplanner") | Out-Null
        Invoke-Adb -Adb $adb -Serial $serial -ArgList @("logcat", "-c") | Out-Null
        $startRun = Invoke-Adb -Adb $adb -Serial $serial -ArgList @(
            "shell", "am", "start", "-W",
            "-n", "com.kelbyvp.tripplanner/org.qtproject.qt.android.bindings.QtActivity"
        )
        if ($startRun.Code -ne 0) {
            $ErrorActionPreference = $prevAdb
            Write-Fail ("am start exited {0}: {1}" -f $startRun.Code, $startRun.Text)
        }

        $deadline = (Get-Date).AddSeconds(45)
        while ((Get-Date) -lt $deadline) {
            Start-Sleep -Seconds 2
            $logRun = Invoke-Adb -Adb $adb -Serial $serial -ArgList @("logcat", "-d")
            $log = $logRun.Text
            if ($log -match "TP_FACE_PROBE FAIL" -or $log -match "FATAL EXCEPTION" -or $log -match "SIGSEGV") {
                $probeFail = $true
                break
            }
            if ($log -match "qt loaded" -and $log -match "yunet faces 1(?!\d)" -and $log -match "sface dim 128(?!\d)") {
                $probeOk = $true
                break
            }
        }

        if (-not $probeFail -and $probeOk) {
            # Brief 25 K8: Doze idle & foreground resume verification
            Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "input", "keyevent", "KEYCODE_HOME") | Out-Null
            Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "dumpsys", "battery", "unplug") | Out-Null
            Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "dumpsys", "deviceidle", "step") | Out-Null
            Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "dumpsys", "deviceidle", "force-idle") | Out-Null
            $dozeState = (Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "dumpsys", "deviceidle", "get")).Text.Trim()
            Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "dumpsys", "battery", "reset") | Out-Null
            Invoke-Adb -Adb $adb -Serial $serial -ArgList @(
                "shell", "am", "start", "-W",
                "-n", "com.kelbyvp.tripplanner/org.qtproject.qt.android.bindings.QtActivity"
            ) | Out-Null
            Start-Sleep -Seconds 2
            $resumedPid = (Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "pidof", "com.kelbyvp.tripplanner")).Text.Trim()
            $postDozeLog = (Invoke-Adb -Adb $adb -Serial $serial -ArgList @("logcat", "-d")).Text
            if ($postDozeLog -match "FATAL EXCEPTION" -or $postDozeLog -match "SIGSEGV") {
                $probeFail = $true
            }
        }
    } finally {
        Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "dumpsys", "battery", "reset") | Out-Null
        if ($priorAirplane -notmatch "enabled") {
            Invoke-Adb -Adb $adb -Serial $serial -ArgList @("shell", "cmd", "connectivity", "airplane-mode", "disable") | Out-Null
        }
        $ErrorActionPreference = $prevAdb
    }

    if ($probeFail) {
        Write-Fail "probe or post-Doze check failed closed"
    }
    if (-not $probeOk) {
        Write-Fail "probe line missing"
    }
    if (-not $resumedPid) {
        Write-Fail "process did not survive Doze resume"
    }
    if ($log -notmatch "qt loaded") {
        Write-Fail "qt loaded missing"
    }
    if ($log -notmatch "onnxruntime\s+(\S+)") {
        Write-Fail "onnxruntime version missing"
    }
    $resolved = [string]$Matches[1]
    $resolved = $resolved.Trim()
    if ($resolved -ne $ortVersion) {
        Write-Fail ("onnxruntime {0} != pin {1}" -f $resolved, $ortVersion)
    }
    if ($log -notmatch "yunet faces 1(?!\d)") {
        Write-Fail "yunet faces is not 1"
    }
    if ($log -notmatch "sface dim 128(?!\d)") {
        Write-Fail "sface dim is not 128"
    }

    Write-Host ("PASS  stage 2  device {0} api {1}  airplane-offline  doze {2}  qt loaded  onnxruntime {3}  yunet faces 1  sface dim 128" -f `
        $model, $api, $dozeState, $resolved)
    exit 0
}
