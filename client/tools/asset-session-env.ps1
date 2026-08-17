# Load TP_URL / TP_ARTWORK_* / TP_TRIP_ID / TP_TRIP_RESERVATION / TP_LIVE_DATE
# into the process for launch.ps1. ASCII only. Empty URL or password stays
# empty. The session then stays idle. Do not write a default host or port.
function Import-AssetSessionEnv {
    param(
        [switch]$SkipUser
    )

    $names = @(
        "TP_URL",
        "TP_ARTWORK_EMAIL",
        "TP_ARTWORK_PASSWORD",
        "TP_TRIP_ID",
        "TP_TRIP_RESERVATION",
        "TP_LIVE_DATE"
    )

    $kept = @{}
    $missing = $false
    foreach ($name in $names) {
        $kept[$name] = [Environment]::GetEnvironmentVariable($name, "Process")
        if (-not $kept[$name]) {
            $missing = $true
        }
    }
    if (-not $missing) {
        return
    }

    $envFile = Join-Path $PSScriptRoot "artwork.env.ps1"
    if (Test-Path -LiteralPath $envFile) {
        . $envFile
        foreach ($name in $names) {
            if ($kept[$name]) {
                [Environment]::SetEnvironmentVariable($name, $kept[$name], "Process")
            }
        }
        return
    }

    if ($SkipUser) {
        return
    }

    foreach ($name in $names) {
        if ($kept[$name]) {
            continue
        }
        $userVal = [Environment]::GetEnvironmentVariable($name, "User")
        if ($userVal) {
            [Environment]::SetEnvironmentVariable($name, $userVal, "Process")
        }
    }
}
