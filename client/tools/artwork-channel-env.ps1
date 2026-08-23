# Load TP_URL / TP_ARTWORK_* / TP_TRIP_* / TP_LIVE_DATE into the process for
# launch.ps1.
# ASCII only. Empty URL or password stays empty. The channel then stays idle.
# Do not write a default host or port.
#
# Brief 10 K17: the trip pick and the voyage date are env only, never compiled
# into client source. TP_TRIP_ID, TP_TRIP_RESERVATION, and TP_LIVE_DATE load the
# same way TP_URL does - from artwork.env.ps1 first, then from User scope - and
# empty still means unused. TP_LIVE_DATE is a voyage date, not the machine
# clock (K8).
function Import-ArtworkChannelEnv {
    param(
        [switch]$SkipUser
    )

    $url = [Environment]::GetEnvironmentVariable("TP_URL", "Process")
    $pw = [Environment]::GetEnvironmentVariable("TP_ARTWORK_PASSWORD", "Process")
    if ($url -and $pw) {
        return
    }

    $envFile = Join-Path $PSScriptRoot "artwork.env.ps1"
    if (Test-Path -LiteralPath $envFile) {
        . $envFile
        return
    }

    if ($SkipUser) {
        return
    }

    foreach ($name in @("TP_URL", "TP_ARTWORK_EMAIL", "TP_ARTWORK_PASSWORD",
                        "TP_TRIP_ID", "TP_TRIP_RESERVATION", "TP_LIVE_DATE")) {
        $userVal = [Environment]::GetEnvironmentVariable($name, "User")
        if ($userVal) {
            [Environment]::SetEnvironmentVariable($name, $userVal, "Process")
        }
    }
}
