# ASCII only. Windows PowerShell 5.1.
# Build, sign, and publish TripPlanner release to public updates channel.
param(
    [string]$Version = "",
    [string]$Notes = "TripPlanner release with auto-update, real-time travel item sync, and offline support",
    [string]$ServerShare = "\\server-2019\Z\Dad\Coding\HealthTracker\pb_public\updates-tripplanner",
    [string]$BaseUrl = "https://pb.rock-my-retirement.com/updates-tripplanner",
    [string]$QtAndroid = "",
    [string]$QtHost = "",
    [string]$Ninja = "",
    # No hard time limits (Kelby's rule). 0 = no limit, the default.
    # ShareCopyTimeoutSec: how long the direct share copy may run.
    # TaskResultWaitSec: how long to wait for TripPlannerPublishCopy's result.
    [int]$ShareCopyTimeoutSec = 0,
    [int]$TaskResultWaitSec = 0
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
. (Join-Path $PSScriptRoot "publish-stage.ps1")

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$cmakeLists = Join-Path $repoRoot "CMakeLists.txt"
if (-not (Test-Path -LiteralPath $cmakeLists)) {
    throw "Missing CMakeLists.txt at $cmakeLists"
}

if (-not $Version) {
    $cmakeText = Get-Content -LiteralPath $cmakeLists -Raw
    if ($cmakeText -match 'project\(TripPlanner\s+VERSION\s+([0-9.]+)') {
        $Version = $Matches[1]
    } else {
        throw "Cannot determine version from CMakeLists.txt"
    }
}

$parts = $Version.Split('.')
$maj = [int]$parts[0]
$min = [int]$parts[1]
$pat = if ($parts.Count -gt 2) { [int]$parts[2] } else { 0 }
$versionCode = $maj * 10000 + $min * 100 + $pat

Write-Host ("Publishing TripPlanner version {0} (versionCode {1})" -f $Version, $versionCode)

# Build & package Android release.
# Dad2023 keeps Qt under D:\SDKs. C:\Qt is an empty mount there, so pass the kit.
$buildScript = Join-Path $PSScriptRoot "build-android.ps1"
$buildArgs = @{}
if ($QtAndroid) { $buildArgs.QtAndroid = $QtAndroid }
if ($QtHost) { $buildArgs.QtHost = $QtHost }
if ($Ninja) { $buildArgs.Ninja = $Ninja }
& $buildScript @buildArgs
if ($LASTEXITCODE -ne 0) {
    throw "build-android.ps1 failed with code $LASTEXITCODE"
}

$buildDir = Join-Path $repoRoot "_work/build-android-arm64"
$signedApk = Join-Path $buildDir "app-release-signed.apk"
if (-not (Test-Path -LiteralPath $signedApk)) {
    throw "Missing signed APK at $signedApk"
}

$apkSize = (Get-Item -LiteralPath $signedApk).Length
$sha256 = (Get-FileHash -LiteralPath $signedApk -Algorithm SHA256).Hash.ToLower()

$versionedApkName = "TripPlanner-$Version-arm64.apk"
$aliasApkName = "TripPlanner-release.apk"

# Staging to local _work/dist
$distDir = Join-Path $repoRoot "_work/dist"
if (-not (Test-Path -LiteralPath $distDir)) {
    New-Item -ItemType Directory -Path $distDir | Out-Null
}
Copy-Item -LiteralPath $signedApk -Destination (Join-Path $distDir $versionedApkName) -Force
Copy-Item -LiteralPath $signedApk -Destination (Join-Path $distDir $aliasApkName) -Force

# Generate latest.json manifest
$manifest = [ordered]@{
    version     = $Version
    versionCode = $versionCode
    releasedAt  = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")
    notes       = $Notes
    platforms   = [ordered]@{
        "android-arm64" = [ordered]@{
            url    = "$BaseUrl/$versionedApkName"
            sha256 = $sha256
            size   = $apkSize
        }
    }
}

$manifestJson = ($manifest | ConvertTo-Json -Depth 5)
$manifestPath = Join-Path $distDir "latest.json"
Write-Utf8NoBom -Path $manifestPath -Text $manifestJson

# The build session is denied on this share (or the call sits there). The copy
# has no time limit unless -ShareCopyTimeoutSec sets one. When it does not land, an interactive scheduled task
# that runs publish-copy.ps1 can. register-publish-copy-task.ps1 makes that task;
# do not run one pointed at a missing file or at another checkout.
$shareResult = Copy-ReleaseShare -Share $ServerShare -Sources @(
    (Join-Path $distDir $versionedApkName),
    (Join-Path $distDir $aliasApkName),
    $manifestPath
) -TimeoutSec $ShareCopyTimeoutSec
if ($shareResult -ne "copied") {
    $taskOk = $false
    $prevTask = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $query = & schtasks.exe /Query /TN "\TripPlannerPublishCopy" /FO LIST /V 2>&1 | ForEach-Object { $_.ToString() }
    $ErrorActionPreference = $prevTask
    $taskLine = @($query | Where-Object { $_ -like "Task To Run:*" } | Select-Object -First 1)
    if ($taskLine.Count -eq 1 -and (Test-ScheduledCopyCommand -RepoRoot $repoRoot -TaskToRun $taskLine[0])) {
        $resultFile = Join-Path $repoRoot "_work\publish-copy-result.txt"
        if (Test-Path -LiteralPath $resultFile) {
            Remove-Item -LiteralPath $resultFile -Force
        }
        $startedAt = Get-Date
        $ErrorActionPreference = "Continue"
        & schtasks.exe /Run /TN "\TripPlannerPublishCopy" | Out-Null
        $ErrorActionPreference = $prevTask
        # No give-up by default: a slow but successful copy is a success.
        $copyResult = Wait-CopyTaskResult -ResultFile $resultFile -StartedAt $startedAt -LimitSec $TaskResultWaitSec -GetState {
            $st = Get-ScheduledTask -TaskName "TripPlannerPublishCopy" -ErrorAction SilentlyContinue
            $si = Get-ScheduledTaskInfo -TaskName "TripPlannerPublishCopy" -ErrorAction SilentlyContinue
            if ($st -and $si) { @{ State = [string]$st.State; LastRunTime = $si.LastRunTime } }
        }
        if ($copyResult -eq "copied") { $taskOk = $true } else { $shareResult = "task-" + $copyResult }
    }
    if (-not $taskOk) {
        Write-Warning ("Server share copy {0}. Artifacts staged in {1}. The phone channel is unchanged until publish-copy.ps1 runs. If TripPlannerPublishCopy is missing or points elsewhere, run app\tools\register-publish-copy-task.ps1 from this checkout." -f $shareResult, $distDir)
        exit 2
    }
    Write-Host ("`nSuccessfully published release via TripPlannerPublishCopy")
} else {
    Write-Host ("`nSuccessfully published release to {0}" -f $ServerShare)
}

Write-Host ""
Write-Host "==========================================================================" -ForegroundColor Green
Write-Host "TripPlanner Release Published Successfully!" -ForegroundColor Green
Write-Host ("Version:        {0} (versionCode {1})" -f $Version, $versionCode)
Write-Host ("SHA-256:        {0}" -f $sha256)
Write-Host ("Size:           {0:N0} bytes" -f $apkSize)
Write-Host ("Public Link:    {0}/{1}" -f $BaseUrl, $aliasApkName) -ForegroundColor Cyan
Write-Host ("Manifest Link:  {0}/latest.json" -f $BaseUrl) -ForegroundColor Cyan
Write-Host "==========================================================================" -ForegroundColor Green
