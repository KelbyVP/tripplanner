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
    [string]$WindowsArtifact = "",
    # No hard time limits (Kelby's rule).
    # ShareStallSec: the direct share copy has no time cap; it is treated as
    # hung only after this many seconds with no progress at all, and then the
    # TripPlannerPublishCopy fallback runs. 0 = never treat it as hung.
    # TaskResultWaitSec: how long to wait for TripPlannerPublishCopy's
    # result. 0 = no limit, the default.
    [int]$ShareStallSec = 300,
    [int]$TaskResultWaitSec = 0
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
. (Join-Path $PSScriptRoot "publish-stage.ps1")
. (Join-Path $PSScriptRoot "android-sign.ps1")
. (Join-Path $PSScriptRoot "version-code.ps1")

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
# The phone publish and the pre-push hook share one gate. A push that skipped
# the hook still cannot build an APK. System32, not the first powershell on PATH.
$gate = Join-Path $repoRoot "tools\local-gate.ps1"
$sysPs = Join-Path $env:SystemRoot "System32\WindowsPowerShell\v1.0\powershell.exe"
if (-not (Test-Path -LiteralPath $sysPs)) {
    throw "System32 PowerShell is missing at $sysPs"
}
& $sysPs -NoProfile -ExecutionPolicy Bypass -File $gate
if ($LASTEXITCODE -ne 0) {
    throw "local gate failed ($LASTEXITCODE)"
}
$cmakeLists = Join-Path $repoRoot "CMakeLists.txt"
if (-not (Test-Path -LiteralPath $cmakeLists)) {
    throw "Missing CMakeLists.txt at $cmakeLists"
}

$cmakeText = Get-Content -LiteralPath $cmakeLists -Raw
if (-not $Version) {
    if ($cmakeText -match 'project\(TripPlanner\s+VERSION\s+([0-9.]+)') {
        $Version = $Matches[1]
    } else {
        throw "Cannot determine version from CMakeLists.txt"
    }
}

$versionCode = Get-VersionCode -Version $Version -CmakeText $cmakeText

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

$winStagedPath = ""
$winName = "TripPlanner-$Version-windows-x64.zip"
if (-not $WindowsArtifact) {
    $autoWin = Join-Path $distDir $winName
    if (Test-Path -LiteralPath $autoWin) { $WindowsArtifact = $autoWin }
}
$platformsMap = [ordered]@{
    "android-arm64" = [ordered]@{
        url    = "$BaseUrl/$versionedApkName"
        sha256 = $sha256
        size   = $apkSize
    }
}
if ($WindowsArtifact -and (Test-Path -LiteralPath $WindowsArtifact)) {
    $winName = [System.IO.Path]::GetFileName($WindowsArtifact)
    $winStagedPath = Join-Path $distDir $winName
    if ($WindowsArtifact -ne $winStagedPath) {
        Copy-Item -LiteralPath $WindowsArtifact -Destination $winStagedPath -Force
    }
    $winSize = (Get-Item -LiteralPath $winStagedPath).Length
    $winSha256 = (Get-FileHash -LiteralPath $winStagedPath -Algorithm SHA256).Hash.ToLower()
    $platformsMap["windows-x64"] = [ordered]@{
        url    = "$BaseUrl/$winName"
        sha256 = $winSha256
        size   = $winSize
    }
}

# Generate latest.json manifest
$manifest = [ordered]@{
    version     = $Version
    versionCode = $versionCode
    releasedAt  = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")
    notes       = $Notes
    platforms   = $platformsMap
}

$manifestJson = ($manifest | ConvertTo-Json -Depth 5)
$manifestPath = Join-Path $distDir "latest.json"
Write-Utf8NoBom -Path $manifestPath -Text $manifestJson

# The build session is denied on this share (or the call sits there). The copy
# has no time cap; a copy with no progress for -ShareStallSec is reported as
# stalled. When it does not land, an interactive scheduled task that runs
# publish-copy.ps1 can. register-publish-copy-task.ps1 makes that task; do not
# run one pointed at a missing file or at another checkout.
$shareSources = @(
    (Join-Path $distDir $versionedApkName),
    (Join-Path $distDir $aliasApkName),
    $manifestPath
)
if ($winStagedPath) { $shareSources += $winStagedPath }
$shareResult = Copy-ReleaseShare -Share $ServerShare -Sources $shareSources -StallSec $ShareStallSec
if ($shareResult -ne "copied") {
    $taskOk = $false
    $resultFile = Join-Path $repoRoot "_work\publish-copy-result.txt"
    # No give-up by default: a slow but successful copy is a success. A
    # failed schtasks /Run is reported, not waited on.
    $copyResult = Invoke-CopyTaskFallback -RepoRoot $repoRoot -ResultFile $resultFile -LimitSec $TaskResultWaitSec -Query {
        $prev = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        & schtasks.exe /Query /TN "\TripPlannerPublishCopy" /FO LIST /V 2>&1 | ForEach-Object { $_.ToString() }
        $ErrorActionPreference = $prev
    } -Run {
        $prev = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        & schtasks.exe /Run /TN "\TripPlannerPublishCopy" 2>&1 | Out-Null
        $code = $LASTEXITCODE
        $ErrorActionPreference = $prev
        $code
    } -GetState {
        $st = Get-ScheduledTask -TaskName "TripPlannerPublishCopy" -ErrorAction SilentlyContinue
        $si = Get-ScheduledTaskInfo -TaskName "TripPlannerPublishCopy" -ErrorAction SilentlyContinue
        if ($st -and $si) { @{ State = [string]$st.State; LastRunTime = $si.LastRunTime } }
    }
    if ($copyResult -eq "copied") { $taskOk = $true } else { $shareResult = $shareResult + ", " + $copyResult }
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
# Read back what landed on the share. The TripPlannerPublishCopy fallback used
# to copy only the APKs and latest.json, so a release could report success while
# the Windows zip it advertised was missing. Every staged file must be on the
# share with the staged SHA-256, or the publish fails.
$shareMismatch = @()
foreach ($src in $shareSources) {
    if (-not $src) { continue }
    $name = [System.IO.Path]::GetFileName($src)
    $onShare = Join-Path $ServerShare $name
    if (-not (Test-Path -LiteralPath $onShare)) { $shareMismatch += "$name (missing on share)"; continue }
    $a = (Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash
    $b = (Get-FileHash -LiteralPath $onShare -Algorithm SHA256).Hash
    if ($a -ne $b) { $shareMismatch += "$name (SHA-256 differs)" } else { Write-Host ("PASS  share {0} sha256={1}" -f $name, $a.ToLower()) }
}
if ($shareMismatch.Count -gt 0) {
    Write-Host ("FAIL  share copy incomplete: " + ($shareMismatch -join ", "))
    exit 3
}
Write-Host "TripPlanner Release Published Successfully!" -ForegroundColor Green
Write-Host ("Version:        {0} (versionCode {1})" -f $Version, $versionCode)
Write-Host ("SHA-256:        {0}" -f $sha256)
Write-Host ("Size:           {0:N0} bytes" -f $apkSize)
Write-Host ("Public Link:    {0}/{1}" -f $BaseUrl, $aliasApkName) -ForegroundColor Cyan
Write-Host ("Manifest Link:  {0}/latest.json" -f $BaseUrl) -ForegroundColor Cyan
Write-Host "==========================================================================" -ForegroundColor Green
