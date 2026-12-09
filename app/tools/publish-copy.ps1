param(
    # Test/dry-run override. The scheduled task passes no arguments.
    [string]$Share = ""
)
# ASCII only. Windows PowerShell 5.1.
# Interactive copy of a staged release onto the updates share.
# The build session cannot write this share. The scheduled task
# TripPlannerPublishCopy runs this file in the logged-on session.
$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$dist = Join-Path $repoRoot "_work\dist"
$result = Join-Path $repoRoot "_work\publish-copy-result.txt"
if (-not $Share) { $Share = "\\server-2019\Z\Dad\Coding\HealthTracker\pb_public\updates-tripplanner" }
$share = $Share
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
    # latest.json names a windows-x64 artifact when the release has one. The
    # fallback used to copy only the two APKs and latest.json, so a release
    # published through this task advertised a Windows zip that never reached
    # the share. Copy it too, and check every copied file by SHA-256.
    $sources = @($versioned, $alias, $manifestPath)
    $winMatch = [regex]::Match($json, '"windows-x64"\s*:\s*\{[^}]*"url"\s*:\s*"([^"]+)"')
    $winListed = $winMatch.Success
    if ($winListed) {
        $winUrl = $winMatch.Groups[1].Value
        $winName = $winUrl.Substring($winUrl.LastIndexOf('/') + 1)
        $winSrc = Join-Path $dist $winName
        if (-not (Test-Path -LiteralPath $winSrc)) { throw "latest.json lists windows-x64 but $winSrc is missing" }
        $sources += $winSrc
    }
    foreach ($src in $sources) {
        if (-not (Test-Path -LiteralPath $src)) { throw "missing $src" }
        $name = [System.IO.Path]::GetFileName($src)
        $final = Join-Path $share $name
        Copy-Item -LiteralPath $src -Destination $final -Force
        $srcHash = (Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash
        $dstHash = (Get-FileHash -LiteralPath $final -Algorithm SHA256).Hash
        if ($srcHash -ne $dstHash) { throw "SHA-256 mismatch on the share for $name" }
    }
    $apkLen = (Get-Item -LiteralPath $versioned).Length
    Write-Utf8NoBom -Path $result -Text ("COPY-OK version={0} apkBytes={1} windows={2} sha256=ok`r`n" -f $version, $apkLen, $winListed)
} catch {
    $dir = Split-Path -Parent $result
    if (-not (Test-Path -LiteralPath $dir)) {
        New-Item -ItemType Directory -Path $dir | Out-Null
    }
    Write-Utf8NoBom -Path $result -Text ("COPY-FAIL {0}`r`n" -f $_.Exception.Message)
    exit 1
}
