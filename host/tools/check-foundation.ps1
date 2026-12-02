# Confirm TripPlanner foundation API is up with schema.
# Human entrypoint for health checks. ASCII only.

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
$root = Get-TripPlannerPbDir $topo
if (-not (Test-Path $root)) { $root = $PSScriptRoot }
$base = Get-TripPlannerProdBase $topo
$peer = Get-TripPlannerPeerHealth $topo

$secretsHelper = Join-TripPlannerPath $root "secrets.ps1"
if (-not (Test-Path $secretsHelper)) {
  $secretsHelper = Join-Path $PSScriptRoot "secrets.ps1"
}
. $secretsHelper
$creds = Get-TripPlannerAdminCreds -Root $root

$body = @{ identity = $creds.Email; password = $creds.Password } | ConvertTo-Json
$auth = Invoke-RestMethod -Uri "$base/api/collections/_superusers/auth-with-password" `
  -Method POST -Body $body -ContentType "application/json"
$cols = Invoke-RestMethod -Uri "$base/api/collections?perPage=200" `
  -Headers @{ Authorization = $auth.token }
$items = @($cols.items | Where-Object { -not $_.name.StartsWith("_") -and $_.type -ne "view" })
Write-Host ("collections " + $items.Count)
Write-Host (($items | ForEach-Object { $_.name } | Sort-Object) -join ", ")

$ht = Invoke-RestMethod -Uri $peer
Write-Host ("health_tracker " + ($ht | ConvertTo-Json -Compress))

$tp = Invoke-RestMethod -Uri "$base/api/health"
Write-Host ("tripplanner " + ($tp | ConvertTo-Json -Compress))

Get-ScheduledTask -TaskName "TripPlannerPocketBase" -ErrorAction SilentlyContinue |
  Format-List TaskName, State

if ($items.Count -lt 25) { exit 1 }
