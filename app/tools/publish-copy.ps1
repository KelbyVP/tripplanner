# ASCII only. Windows PowerShell 5.1.
# Interactive copy of a staged release onto the updates share.
# The build session cannot write this share. The scheduled task
# TripPlannerPublishCopy runs this file in the logged-on session.
$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$dist = Join-Path $repoRoot "_work\dist"
$result = Join-Path $repoRoot "_work\publish-copy-result.txt"
$share = "\\server-2019\Z\Dad\Coding\HealthTracker\pb_public\updates-tripplanner"
. (Join-Path $PSScriptRoot "publish-stage.ps1")
. (Join-Path $PSScriptRoot "android-sign.ps1")
try {
    $manifestPath = Join-Path $dist "latest.json"
    $raw = [System.IO.File]::ReadAllBytes($manifestPath)
    if ($raw.Length -lt 1 -or $raw[0] -ne 123) {
        throw "latest.json is missing or starts with a BOM"
    }
    $json = [System.IO.File]::ReadAllText($manifestPath)
    if ($json -notmatch '"version"\s*:\s*"([^"]+)"') {
        throw "latest.json has no version"
    }
    $version = $Matches[1]
    $versioned = Join-Path $dist ("TripPlanner-{0}-arm64.apk" -f $version)
    $alias = Join-Path $dist "TripPlanner-release.apk"
    foreach ($src in @($versioned, $alias, $manifestPath)) {
        if (-not (Test-Path -LiteralPath $src)) { throw "missing $src" }
        $name = [System.IO.Path]::GetFileName($src)
        Copy-Item -LiteralPath $src -Destination (Join-Path $share $name) -Force
    }
    $apkLen = (Get-Item -LiteralPath $versioned).Length
    Write-Utf8NoBom -Path $result -Text ("COPY-OK version={0} apkBytes={1}`r`n" -f $version, $apkLen)
} catch {
    $dir = Split-Path -Parent $result
    if (-not (Test-Path -LiteralPath $dir)) {
        New-Item -ItemType Directory -Path $dir | Out-Null
    }
    Write-Utf8NoBom -Path $result -Text ("COPY-FAIL {0}`r`n" -f $_.Exception.Message)
    exit 1
}
