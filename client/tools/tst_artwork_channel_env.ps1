# Isolated tests for Import-ArtworkChannelEnv. ASCII only.
# Does not read or write User-scope env. Save/restore process TP_*.
$ErrorActionPreference = "Stop"
$script:FailCount = 0

function Write-Case([string]$Name, [bool]$Ok, [string]$Detail) {
    if ($Ok) {
        Write-Host "PASS $Name"
    } else {
        Write-Host "FAIL $Name - $Detail"
        $script:FailCount++
    }
}

$Loader = Join-Path $PSScriptRoot "artwork-channel-env.ps1"
if (-not (Test-Path -LiteralPath $Loader)) {
    Write-Host "FAIL loader missing: $Loader"
    exit 1
}

$Launch = Join-Path $PSScriptRoot "launch.ps1"
$loaderSrc = Get-Content -LiteralPath $Loader -Raw
$launchSrc = ""
if (Test-Path -LiteralPath $Launch) {
    $launchSrc = Get-Content -LiteralPath $Launch -Raw
}

$banned = ($loaderSrc -match ':8091') -or ($loaderSrc -match '100\.102\.12\.105')
Write-Case "loader-no-hardcoded-url" (-not $banned) "loader contains :8091 or 100.102.12.105"

$launchBanned = ($launchSrc -match ':8091') -or ($launchSrc -match '100\.102\.12\.105')
Write-Case "launch-no-hardcoded-url" (-not $launchBanned) "launch.ps1 contains :8091 or 100.102.12.105"

$launchHooks = ($launchSrc -match 'artwork-channel-env\.ps1') -and ($launchSrc -match 'Import-ArtworkChannelEnv')
Write-Case "launch-hooks-loader" $launchHooks "launch.ps1 does not call Import-ArtworkChannelEnv"

$listsTrip = ($loaderSrc -match 'TP_TRIP_ID') -and ($loaderSrc -match 'TP_TRIP_RESERVATION') -and ($loaderSrc -match 'TP_LIVE_DATE')
Write-Case "loader-lists-trip-identity" $listsTrip "loader does not list TP_TRIP_ID / TP_TRIP_RESERVATION / TP_LIVE_DATE"

$saved = @{
    TP_URL               = [Environment]::GetEnvironmentVariable("TP_URL", "Process")
    TP_ARTWORK_EMAIL     = [Environment]::GetEnvironmentVariable("TP_ARTWORK_EMAIL", "Process")
    TP_ARTWORK_PASSWORD  = [Environment]::GetEnvironmentVariable("TP_ARTWORK_PASSWORD", "Process")
    TP_TRIP_ID           = [Environment]::GetEnvironmentVariable("TP_TRIP_ID", "Process")
    TP_TRIP_RESERVATION  = [Environment]::GetEnvironmentVariable("TP_TRIP_RESERVATION", "Process")
    TP_LIVE_DATE         = [Environment]::GetEnvironmentVariable("TP_LIVE_DATE", "Process")
}

$tpNames = @(
    "TP_URL", "TP_ARTWORK_EMAIL", "TP_ARTWORK_PASSWORD",
    "TP_TRIP_ID", "TP_TRIP_RESERVATION", "TP_LIVE_DATE"
)

function Clear-TpProcess {
    foreach ($n in $tpNames) {
        [Environment]::SetEnvironmentVariable($n, $null, "Process")
    }
}

function Restore-TpProcess {
    foreach ($n in $tpNames) {
        [Environment]::SetEnvironmentVariable($n, $saved[$n], "Process")
    }
}

$tmp = Join-Path $env:TEMP ("tp-art-env-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $tmp | Out-Null
$tmpLoader = Join-Path $tmp "artwork-channel-env.ps1"
Copy-Item -LiteralPath $Loader -Destination $tmpLoader

try {
    . $tmpLoader
    if (-not (Get-Command Import-ArtworkChannelEnv -ErrorAction SilentlyContinue)) {
        Write-Host "FAIL Import-ArtworkChannelEnv is not defined"
        $script:FailCount++
        throw "missing function"
    }

    Clear-TpProcess
    Import-ArtworkChannelEnv -SkipUser
    $u = [Environment]::GetEnvironmentVariable("TP_URL", "Process")
    $p = [Environment]::GetEnvironmentVariable("TP_ARTWORK_PASSWORD", "Process")
    $trip = [Environment]::GetEnvironmentVariable("TP_TRIP_ID", "Process")
    $res = [Environment]::GetEnvironmentVariable("TP_TRIP_RESERVATION", "Process")
    $live = [Environment]::GetEnvironmentVariable("TP_LIVE_DATE", "Process")
    $empty = [string]::IsNullOrEmpty($u) -and [string]::IsNullOrEmpty($p) -and [string]::IsNullOrEmpty($trip) -and [string]::IsNullOrEmpty($res) -and [string]::IsNullOrEmpty($live)
    Write-Case "empty-stays-empty" $empty ("url='" + $u + "' trip='" + $trip + "'")

    Clear-TpProcess
    [Environment]::SetEnvironmentVariable("TP_URL", "http://already.set.test", "Process")
    [Environment]::SetEnvironmentVariable("TP_ARTWORK_PASSWORD", "proc-secret", "Process")
    [Environment]::SetEnvironmentVariable("TP_ARTWORK_EMAIL", "proc@test.local", "Process")
    [Environment]::SetEnvironmentVariable("TP_TRIP_ID", "proc-trip", "Process")
    [Environment]::SetEnvironmentVariable("TP_TRIP_RESERVATION", "proc-res", "Process")
    [Environment]::SetEnvironmentVariable("TP_LIVE_DATE", "2026-09-28", "Process")
    $envFile = Join-Path $tmp "artwork.env.ps1"
    Set-Content -LiteralPath $envFile -Value @"
`$env:TP_URL = "http://from-file.test"
`$env:TP_ARTWORK_PASSWORD = "file-secret"
`$env:TP_ARTWORK_EMAIL = "file@test.local"
`$env:TP_TRIP_ID = "file-trip"
`$env:TP_TRIP_RESERVATION = "file-res"
`$env:TP_LIVE_DATE = "2026-10-05"
"@ -Encoding ASCII
    Import-ArtworkChannelEnv -SkipUser
    $u = [Environment]::GetEnvironmentVariable("TP_URL", "Process")
    $p = [Environment]::GetEnvironmentVariable("TP_ARTWORK_PASSWORD", "Process")
    $e = [Environment]::GetEnvironmentVariable("TP_ARTWORK_EMAIL", "Process")
    $trip = [Environment]::GetEnvironmentVariable("TP_TRIP_ID", "Process")
    $res = [Environment]::GetEnvironmentVariable("TP_TRIP_RESERVATION", "Process")
    $live = [Environment]::GetEnvironmentVariable("TP_LIVE_DATE", "Process")
    $same = ($u -eq "http://already.set.test") -and ($p -eq "proc-secret") -and ($e -eq "proc@test.local") -and ($trip -eq "proc-trip") -and ($res -eq "proc-res") -and ($live -eq "2026-09-28")
    Write-Case "process-already-set" $same ("url='" + $u + "' trip='" + $trip + "'")

    Clear-TpProcess
    Import-ArtworkChannelEnv -SkipUser
    $u = [Environment]::GetEnvironmentVariable("TP_URL", "Process")
    $p = [Environment]::GetEnvironmentVariable("TP_ARTWORK_PASSWORD", "Process")
    $e = [Environment]::GetEnvironmentVariable("TP_ARTWORK_EMAIL", "Process")
    $trip = [Environment]::GetEnvironmentVariable("TP_TRIP_ID", "Process")
    $res = [Environment]::GetEnvironmentVariable("TP_TRIP_RESERVATION", "Process")
    $live = [Environment]::GetEnvironmentVariable("TP_LIVE_DATE", "Process")
    $fromFile = ($u -eq "http://from-file.test") -and ($p -eq "file-secret") -and ($e -eq "file@test.local") -and ($trip -eq "file-trip") -and ($res -eq "file-res") -and ($live -eq "2026-10-05")
    Write-Case "env-file-import" $fromFile ("url='" + $u + "' trip='" + $trip + "'")
} catch {
    if ($_.Exception.Message -ne "missing function") {
        Write-Host ("FAIL exception: " + $_.Exception.Message)
        $script:FailCount++
    }
} finally {
    Restore-TpProcess
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
}

if ($script:FailCount -gt 0) {
    Write-Host ("FAIL artwork-channel-env " + $script:FailCount)
    exit 1
}
Write-Host "PASS artwork-channel-env"
exit 0
