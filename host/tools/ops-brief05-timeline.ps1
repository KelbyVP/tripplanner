# Brief 05 timeline ops on the house server. ASCII only.
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
Show-TripPlannerHealth (Get-TripPlannerProdBase $topo) (Get-TripPlannerPeerHealth $topo)
$ops = Connect-TripPlannerOps
$root = $ops.Root
$tools = $ops.Tools
$base = $ops.Base
$creds = $ops.Creds
$h = $ops.Headers

$occFields = Get-TripPlannerFieldNames $base $h "occasions"
Write-Host ("occasions has label=" + ($occFields -contains "label"))
if (-not ($occFields -contains "label")) { throw "migration 008 missing occasions.label" }

Write-Host "=== seed timeline ==="
$env:TP_URL = $base
$env:TP_ADMIN_EMAIL = $creds.Email
$env:TP_ADMIN_PASSWORD = $creds.Password
Push-Location $tools
try {
  node ".\seed-escape-timeline.mjs"
  if ($LASTEXITCODE -ne 0) { throw "seed-escape-timeline exit $LASTEXITCODE" }
} finally {
  Pop-Location
}

$trips = Invoke-RestMethod -Uri "$base/api/collections/trips/records?perPage=20" -Headers $h
$escape = $null
foreach ($t in $trips.items) {
  if ($t.reservation -eq "65851725") { $escape = $t; break }
}
if (-not $escape) { throw "Escape trip missing" }

$days = Invoke-RestMethod -Uri (
  "$base/api/collections/days/records?perPage=50&filter=" +
  [uri]::EscapeDataString('trip="' + $escape.id + '"')
) -Headers $h
Write-Host ("escape_days=" + $days.totalItems)
if ($days.totalItems -lt 17) { throw "expected 17 days, got $($days.totalItems)" }

$occs = Invoke-RestMethod -Uri (
  "$base/api/collections/occasions/records?perPage=200&filter=" +
  [uri]::EscapeDataString('scope="' + $escape.scope + '"')
) -Headers $h
Write-Host ("escape_occasions_scopeA=" + $occs.totalItems)
if ($occs.totalItems -lt 40) { throw "expected ~70 occasions, got $($occs.totalItems)" }

Write-Host "OPS_BRIEF05_OK"
exit 0
