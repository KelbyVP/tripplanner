# Download the already-signed Android APK from the public update channel.
# USB-install that file on a plugged-in phone. Does not need the keystore.
param(
    [string]$LatestUrl = "",
    [string]$OutDir = "",
    [switch]$Install
)

$ErrorActionPreference = "Stop"
if (-not $LatestUrl) {
    $candidates = @(
        (Join-Path $PSScriptRoot "..\.cursor\house.json"),
        (Join-Path $PSScriptRoot "..\..\.cursor\house.json"),
        (Join-Path (Get-Location) ".cursor\house.json")
    )
    $house = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $house) { throw "Pass -LatestUrl or run from a repo with .cursor/house.json" }
    $LatestUrl = (Get-Content -Raw $house | ConvertFrom-Json).latest_json
}
if (-not $LatestUrl) { throw "house.json has no latest_json" }
if (-not $OutDir) { $OutDir = Join-Path ([Environment]::GetFolderPath("Downloads")) "kvp-phone-apk" }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$manifestPath = Join-Path $OutDir "latest.json"
Invoke-WebRequest -Uri $LatestUrl -OutFile $manifestPath -UseBasicParsing
$m = Get-Content -Raw $manifestPath | ConvertFrom-Json
$plat = $m.platforms."android-arm64"
if (-not $plat) { throw "latest.json has no android-arm64" }
$apkUrl = [string]$plat.url
$name = Split-Path -Leaf ([Uri]$apkUrl).AbsolutePath
$apk = Join-Path $OutDir $name
Invoke-WebRequest -Uri $apkUrl -OutFile $apk -UseBasicParsing
Write-Host ("APK {0} version {1} -> {2}" -f $name, $m.version, $apk)
if ($Install) {
    & adb install -r $apk
    if ($LASTEXITCODE -ne 0) { throw "adb install failed" }
}
