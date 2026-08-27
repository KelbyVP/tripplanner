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

$Launch = Join-Path $PSScriptRoot "..\..\app\tools\launch.ps1"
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

# Brief 10 K17: the trip pick and the voyage date are env only, never compiled
# into client source. The loader must carry all six names, not just the three
# Brief 06b shipped.
$TpNames = @("TP_URL", "TP_ARTWORK_EMAIL", "TP_ARTWORK_PASSWORD",
             "TP_TRIP_ID", "TP_TRIP_RESERVATION", "TP_LIVE_DATE")

$loaderNamesAll = $true
$missingNames = @()
foreach ($name in $TpNames) {
    if ($loaderSrc -notmatch [regex]::Escape($name)) {
        $loaderNamesAll = $false
        $missingNames += $name
    }
}
Write-Case "loader-names-every-env" $loaderNamesAll ("loader omits: " + ($missingNames -join ", "))

$saved = @{}
foreach ($n in $TpNames) {
    $saved[$n] = [Environment]::GetEnvironmentVariable($n, "Process")
}

function Clear-TpProcess {
    foreach ($n in $TpNames) {
        [Environment]::SetEnvironmentVariable($n, $null, "Process")
    }
}

function Restore-TpProcess {
    foreach ($n in $TpNames) {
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
    $empty = [string]::IsNullOrEmpty($u) -and [string]::IsNullOrEmpty($p)
    Write-Case "empty-stays-empty" $empty ("url='" + $u + "' pw='" + $p + "'")

    $stillEmpty = $true
    $setNames = @()
    foreach ($n in @("TP_TRIP_ID", "TP_TRIP_RESERVATION", "TP_LIVE_DATE")) {
        $v = [Environment]::GetEnvironmentVariable($n, "Process")
        if (-not [string]::IsNullOrEmpty($v)) {
            $stillEmpty = $false
            $setNames += ($n + "='" + $v + "'")
        }
    }
    Write-Case "trip-env-empty-stays-empty" $stillEmpty ("set: " + ($setNames -join " "))

    Clear-TpProcess
    [Environment]::SetEnvironmentVariable("TP_URL", "http://already.set.test", "Process")
    [Environment]::SetEnvironmentVariable("TP_ARTWORK_PASSWORD", "proc-secret", "Process")
    [Environment]::SetEnvironmentVariable("TP_ARTWORK_EMAIL", "proc@test.local", "Process")
    [Environment]::SetEnvironmentVariable("TP_TRIP_ID", "proc-trip", "Process")
    [Environment]::SetEnvironmentVariable("TP_TRIP_RESERVATION", "11111111", "Process")
    [Environment]::SetEnvironmentVariable("TP_LIVE_DATE", "2026-09-28", "Process")
    $envFile = Join-Path $tmp "artwork.env.ps1"
    Set-Content -LiteralPath $envFile -Value @"
`$env:TP_URL = "http://from-file.test"
`$env:TP_ARTWORK_PASSWORD = "file-secret"
`$env:TP_ARTWORK_EMAIL = "file@test.local"
`$env:TP_TRIP_ID = "file-trip"
`$env:TP_TRIP_RESERVATION = "65851725"
`$env:TP_LIVE_DATE = "2026-10-05"
"@ -Encoding ASCII
    Import-ArtworkChannelEnv -SkipUser
    $u = [Environment]::GetEnvironmentVariable("TP_URL", "Process")
    $p = [Environment]::GetEnvironmentVariable("TP_ARTWORK_PASSWORD", "Process")
    $e = [Environment]::GetEnvironmentVariable("TP_ARTWORK_EMAIL", "Process")
    $same = ($u -eq "http://already.set.test") -and ($p -eq "proc-secret") -and ($e -eq "proc@test.local")
    Write-Case "process-already-set" $same ("url='" + $u + "' email='" + $e + "'")

    $t = [Environment]::GetEnvironmentVariable("TP_TRIP_ID", "Process")
    $r = [Environment]::GetEnvironmentVariable("TP_TRIP_RESERVATION", "Process")
    $d = [Environment]::GetEnvironmentVariable("TP_LIVE_DATE", "Process")
    $tripSame = ($t -eq "proc-trip") -and ($r -eq "11111111") -and ($d -eq "2026-09-28")
    Write-Case "trip-env-process-wins" $tripSame ("trip='" + $t + "' res='" + $r + "' date='" + $d + "'")

    Clear-TpProcess
    Import-ArtworkChannelEnv -SkipUser
    $u = [Environment]::GetEnvironmentVariable("TP_URL", "Process")
    $p = [Environment]::GetEnvironmentVariable("TP_ARTWORK_PASSWORD", "Process")
    $e = [Environment]::GetEnvironmentVariable("TP_ARTWORK_EMAIL", "Process")
    $fromFile = ($u -eq "http://from-file.test") -and ($p -eq "file-secret") -and ($e -eq "file@test.local")
    Write-Case "env-file-import" $fromFile ("url='" + $u + "' email='" + $e + "'")

    $t = [Environment]::GetEnvironmentVariable("TP_TRIP_ID", "Process")
    $r = [Environment]::GetEnvironmentVariable("TP_TRIP_RESERVATION", "Process")
    $d = [Environment]::GetEnvironmentVariable("TP_LIVE_DATE", "Process")
    $tripFromFile = ($t -eq "file-trip") -and ($r -eq "65851725") -and ($d -eq "2026-10-05")
    Write-Case "trip-env-file-import" $tripFromFile ("trip='" + $t + "' res='" + $r + "' date='" + $d + "'")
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
