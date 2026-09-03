# The one home for resolving the built TripPlannerApp.exe. Dot-source it.
#
# ASCII ONLY. Same reason as verify-ui.ps1: Windows PowerShell 5.1 reads a
# BOM-less file as ANSI.
#
# The repo-root build comes first, because that is the tree tools/verify-ui.ps1
# configures and builds (CLAUDE.md: configure from the repo root, cmake -S .,
# not -S client), so it is the only one guaranteed to hold the code under test.
# client/_work/build stays as a fallback for an older checkout that was built
# the other way; on this machine it held a 2026-08-26 binary that predated
# Ports, Pack, Memories and Brief 19, so anything preferring it validated,
# plated or pinned an app that was not the one being gated.
#
# Returns "" when nothing is built, so each caller can fail in its own words.
function Get-TpAppExePath {
    param(
        [Parameter(Mandatory = $true)][string]$RepoRoot,
        [string]$Config = "Release"
    )
    foreach ($dir in @(
            (Join-Path $RepoRoot "_work\build"),
            (Join-Path $RepoRoot "client\_work\build"))) {
        $direct = Join-Path $dir "TripPlannerApp.exe"
        if (Test-Path $direct) { return $direct }
        $configured = Join-Path $dir (Join-Path $Config "TripPlannerApp.exe")
        if (Test-Path $configured) { return $configured }
    }
    return ""
}
