# ASCII only. Windows PowerShell 5.1.
# Build, sign, and publish TripPlanner release to public updates channel.
param(
    [string]$Version = "",
    [string]$Notes = "TripPlanner release with auto-update, real-time travel item sync, and offline support",
    [string]$ServerShare = "\\server-2019\Z\Dad\Coding\HealthTracker\pb_public\updates-tripplanner",
    [string]$BaseUrl = "https://pb.rock-my-retirement.com/updates-tripplanner",
    [string]$QtAndroid = "",
    [string]$QtHost = "",
    [string]$Ninja = ""
)

$ErrorActionPreference = "Stop"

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
Set-Content -LiteralPath $manifestPath -Value $manifestJson -Encoding utf8

# Publish to server-2019 share if reachable
if (Test-Path -LiteralPath $ServerShare) {
    Copy-Item -LiteralPath (Join-Path $distDir $versionedApkName) -Destination (Join-Path $ServerShare $versionedApkName) -Force
    Copy-Item -LiteralPath (Join-Path $distDir $aliasApkName) -Destination (Join-Path $ServerShare $aliasApkName) -Force
    Copy-Item -LiteralPath $manifestPath -Destination (Join-Path $ServerShare "latest.json") -Force
    Write-Host ("`nSuccessfully published release to {0}" -f $ServerShare)
} else {
    Write-Warning ("Server share not reachable: {0}. Artifacts staged in _work/dist." -f $ServerShare)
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
