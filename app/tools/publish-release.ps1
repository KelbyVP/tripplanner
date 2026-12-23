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
    [switch]$AllowDebugKeystore,
    # No hard time limits (Kelby's rule).
    [int]$ShareStallSec = 300,
    [int]$TaskResultWaitSec = 0
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
. (Join-Path $PSScriptRoot "publish-stage.ps1")
. (Join-Path $PSScriptRoot "android-sign.ps1")
. (Join-Path $PSScriptRoot "version-code.ps1")

function Format-HtmlText([string]$Raw) {
    if (-not $Raw) { return "" }
    return [System.Net.WebUtility]::HtmlEncode($Raw)
}

function Format-ByteCount([long]$Bytes) {
    if ($Bytes -le 0) { return "unavailable" }
    $mb = [Math]::Round($Bytes / 1048576.0, 1)
    return ("{0:N1} MB ({1:N0} bytes)" -f $mb, $Bytes)
}

if (-not $AllowDebugKeystore) {
    if ([string]::IsNullOrWhiteSpace($env:TP_RELEASE_KEYSTORE_PATH)) {
        throw "FAIL-CLOSED: TP_RELEASE_KEYSTORE_PATH is unset. Set release keystore credentials or pass -AllowDebugKeystore explicitly."
    }
    if (-not (Test-Path -LiteralPath $env:TP_RELEASE_KEYSTORE_PATH)) {
        throw ("FAIL-CLOSED: TP_RELEASE_KEYSTORE_PATH not found at {0}" -f $env:TP_RELEASE_KEYSTORE_PATH)
    }
    if ([string]::IsNullOrWhiteSpace($env:TP_RELEASE_KEYSTORE_PASSWORD) -or [string]::IsNullOrWhiteSpace($env:TP_RELEASE_KEY_ALIAS)) {
        throw "FAIL-CLOSED: TP_RELEASE_KEYSTORE_PASSWORD and TP_RELEASE_KEY_ALIAS are required when publishing a release."
    }
}

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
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
$releasedAt = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")

Write-Host ("Publishing TripPlanner version {0} (versionCode {1})" -f $Version, $versionCode)

# Build & package Android release.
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

# Prefer TripPlanner-<Version>-Setup.exe over TripPlanner-<Version>-windows-x64.zip
$winStagedPath = ""
$winAliasStagedPath = ""
$winName = ""
$winSize = 0
$winSha256 = ""
if (-not $WindowsArtifact) {
    $preferredSetup = Join-Path $distDir "TripPlanner-$Version-Setup.exe"
    $fallbackZip = Join-Path $distDir "TripPlanner-$Version-windows-x64.zip"
    if (Test-Path -LiteralPath $preferredSetup) {
        $WindowsArtifact = $preferredSetup
    } elseif (Test-Path -LiteralPath $fallbackZip) {
        $WindowsArtifact = $fallbackZip
    }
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
    if ($winName.ToLowerInvariant().EndsWith(".exe") -and $winName -ne "TripPlanner-Setup.exe") {
        $winAliasStagedPath = Join-Path $distDir "TripPlanner-Setup.exe"
        Copy-Item -LiteralPath $winStagedPath -Destination $winAliasStagedPath -Force
    }
    $winSize = (Get-Item -LiteralPath $winStagedPath).Length
    $winSha256 = (Get-FileHash -LiteralPath $winStagedPath -Algorithm SHA256).Hash.ToLower()
    $platformsMap["windows-x64"] = [ordered]@{
        url    = "$BaseUrl/$winName"
        sha256 = $winSha256
        size   = $winSize
    }
}

# Stage clip_vision_int8.onnx under _work/dist/models when present.
$stagedModelPath = ""
$sourceModelPath = Join-Path $repoRoot "app\assets\models\clip_vision_int8.onnx"
if (Test-Path -LiteralPath $sourceModelPath) {
    $distModelsDir = Join-Path $distDir "models"
    New-Item -ItemType Directory -Force -Path $distModelsDir | Out-Null
    $stagedModelPath = Join-Path $distModelsDir "clip_vision_int8.onnx"
    Copy-Item -LiteralPath $sourceModelPath -Destination $stagedModelPath -Force
}

# Generate latest.json manifest
$manifest = [ordered]@{
    version     = $Version
    versionCode = $versionCode
    releasedAt  = $releasedAt
    notes       = $Notes
    platforms   = $platformsMap
}

$manifestJson = ($manifest | ConvertTo-Json -Depth 5)
$manifestPath = Join-Path $distDir "latest.json"
Write-Utf8NoBom -Path $manifestPath -Text $manifestJson

# Render download page index.html from app/tools/download-page.html
$templatePath = Join-Path $PSScriptRoot "download-page.html"
if (-not (Test-Path -LiteralPath $templatePath)) {
    throw "Missing download page template at $templatePath"
}
$pageHtml = [System.IO.File]::ReadAllText($templatePath)
$winDisplayName = if ($winName) { $winName } else { "TripPlanner-$Version-Setup.exe" }
$winDisplayUrl = if ($winName) { "$BaseUrl/$winName" } else { "#" }
$winDisplaySha = if ($winSha256) { $winSha256 } else { "not staged in this publish" }
$winBtnClass = if ($winName) { "" } else { "disabled" }

$replacements = @{
    "{{VERSION}}"              = Format-HtmlText $Version
    "{{RELEASED_AT}}"          = Format-HtmlText $releasedAt
    "{{NOTES}}"                = Format-HtmlText $Notes
    "{{WIN_BTN_CLASS}}"        = $winBtnClass
    "{{WIN_INSTALLER_URL}}"    = Format-HtmlText $winDisplayUrl
    "{{WIN_INSTALLER_NAME}}"   = Format-HtmlText $winDisplayName
    "{{WIN_INSTALLER_SHA256}}" = Format-HtmlText $winDisplaySha
    "{{WIN_INSTALLER_SIZE}}"   = Format-HtmlText (Format-ByteCount $winSize)
    "{{ANDROID_APK_URL}}"      = Format-HtmlText "$BaseUrl/$versionedApkName"
    "{{ANDROID_APK_NAME}}"     = Format-HtmlText $versionedApkName
    "{{ANDROID_APK_SHA256}}"   = Format-HtmlText $sha256
    "{{ANDROID_APK_SIZE}}"     = Format-HtmlText (Format-ByteCount $apkSize)
}
foreach ($token in $replacements.Keys) {
    $pageHtml = $pageHtml.Replace($token, $replacements[$token])
}
$indexHtmlPath = Join-Path $distDir "index.html"
Write-Utf8NoBom -Path $indexHtmlPath -Text $pageHtml

$shareSources = @(
    (Join-Path $distDir $versionedApkName),
    (Join-Path $distDir $aliasApkName),
    $manifestPath,
    $indexHtmlPath
)
if ($winStagedPath) { $shareSources += $winStagedPath }
if ($winAliasStagedPath) { $shareSources += $winAliasStagedPath }

$shareResult = Copy-ReleaseShare -Share $ServerShare -Sources $shareSources -StallSec $ShareStallSec
if ($shareResult -eq "copied" -and $stagedModelPath) {
    $shareResult = Copy-ReleaseShare -Share $ServerShare -Subdir "models" -Sources @($stagedModelPath) -StallSec $ShareStallSec
}
if ($shareResult -ne "copied") {
    $taskOk = $false
    $resultFile = Join-Path $repoRoot "_work\publish-copy-result.txt"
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
if ($stagedModelPath) {
    $onShareModel = Join-Path (Join-Path $ServerShare "models") "clip_vision_int8.onnx"
    if (-not (Test-Path -LiteralPath $onShareModel)) {
        $shareMismatch += "models/clip_vision_int8.onnx (missing on share)"
    } else {
        $aModel = (Get-FileHash -LiteralPath $stagedModelPath -Algorithm SHA256).Hash
        $bModel = (Get-FileHash -LiteralPath $onShareModel -Algorithm SHA256).Hash
        if ($aModel -ne $bModel) {
            $shareMismatch += "models/clip_vision_int8.onnx (SHA-256 differs)"
        } else {
            Write-Host ("PASS  share models/clip_vision_int8.onnx sha256={0}" -f $aModel.ToLower())
        }
    }
}
if ($shareMismatch.Count -gt 0) {
    Write-Host ("FAIL  share copy incomplete: " + ($shareMismatch -join ", "))
    exit 3
}
Write-Host "TripPlanner Release Published Successfully!" -ForegroundColor Green
Write-Host ("Version:        {0} (versionCode {1})" -f $Version, $versionCode)
Write-Host ("SHA-256:        {0}" -f $sha256)
Write-Host ("Size:           {0:N0} bytes" -f $apkSize)
Write-Host ("Download Page:  {0}/index.html" -f $BaseUrl) -ForegroundColor Cyan
Write-Host ("Public Link:    {0}/{1}" -f $BaseUrl, $aliasApkName) -ForegroundColor Cyan
Write-Host ("Manifest Link:  {0}/latest.json" -f $BaseUrl) -ForegroundColor Cyan
Write-Host "==========================================================================" -ForegroundColor Green
