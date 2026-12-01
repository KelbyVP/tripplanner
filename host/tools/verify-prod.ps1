#requires -Version 5.1
<#
.SYNOPSIS
  Read-only production probe. ASCII only (Windows PowerShell 5.1).

.DESCRIPTION
  Superuser GET of live rules vs RULES, row counts vs a content manifest,
  and the 006 unique concern_key index. Fail closed. Does not write rows.
  Does not talk to the health-tracker port and does not stop the production listener.
#>
param(
  [string]$Url = "",
  [string]$ManifestPath = "",
  [string]$AdminEmail = "",
  [string]$AdminPassword = ""
)

$ErrorActionPreference = "Stop"

function Write-Fail([string]$msg) {
  Write-Host "FAIL  $msg"
  exit 1
}

# Two levels: this script lives in host\tools\, so the repository root is two
# directories up. One level was right while it lived in tools\ and became
# host\ at the Keel refile, which sent the secrets lookup to host\host\ and so
# fell back to the environment without ever saying it had.
$Root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$Mjs = Join-Path $PSScriptRoot "verify-prod.mjs"

if (-not $Url) { $Url = [string]$env:TP_URL }
if (-not $ManifestPath) { $ManifestPath = [string]$env:TP_CONTENT_MANIFEST }
if (-not $AdminEmail) { $AdminEmail = [string]$env:TP_ADMIN_EMAIL }
if (-not $AdminPassword) { $AdminPassword = [string]$env:TP_ADMIN_PASSWORD }

if (-not $AdminEmail -or -not $AdminPassword) {
  $secretsHelper = Join-Path $PSScriptRoot "secrets.ps1"
  if (Test-Path $secretsHelper) {
    . $secretsHelper
    try {
      $creds = Get-TripPlannerAdminCreds -Root (Join-Path $Root "host")
      if (-not $AdminEmail) { $AdminEmail = [string]$creds.Email }
      if (-not $AdminPassword) { $AdminPassword = [string]$creds.Password }
    } catch {}
  }
}

if (-not $Url) { Write-Fail "TP_URL / -Url required" }
. (Join-Path $PSScriptRoot "ops-common.ps1")
$healthPort = [string](Get-TripPlannerTopology).health_tracker_port
if ($Url -match (":" + $healthPort + "(\D|$)")) {
  Write-Fail ("refusing Health Tracker port " + $healthPort)
}
if (-not $ManifestPath) { Write-Fail "TP_CONTENT_MANIFEST / -ManifestPath required" }
if (-not (Test-Path -LiteralPath $ManifestPath)) {
  Write-Fail ("unreadable manifest: " + $ManifestPath)
}
if (-not $AdminEmail -or -not $AdminPassword) {
  Write-Fail "TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD required"
}
if (-not (Test-Path -LiteralPath $Mjs)) { Write-Fail ("missing " + $Mjs) }

$node = Get-Command node -ErrorAction SilentlyContinue
if (-not $node) { Write-Fail "node is missing" }

$env:TP_URL = $Url
$env:TP_ADMIN_EMAIL = $AdminEmail
$env:TP_ADMIN_PASSWORD = $AdminPassword
$env:TP_CONTENT_MANIFEST = $ManifestPath

& node $Mjs --manifest $ManifestPath --url $Url
if ($null -eq $LASTEXITCODE) { Write-Fail "node did not return an exit code" }
exit $LASTEXITCODE
