# Brief 03 ops close-out checks on the house server.
# ASCII only. Full paths. Does not send FCM.
param(
  [switch]$SkipSeed
)

$ErrorActionPreference = "Stop"

# Paths, secrets, both health probes and the superuser auth live once, in
# ops-common.ps1. Only this brief's checks are below.
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
Show-TripPlannerHealth (Get-TripPlannerProdBase $topo) (Get-TripPlannerPeerHealth $topo)
$ops = Connect-TripPlannerOps
$root = $ops.Root
$pbRoot = $ops.PbRoot
$tools = $ops.Tools
$base = $ops.Base
$creds = $ops.Creds
$h = $ops.Headers

Write-Host "=== migrations on disk ==="
Get-ChildItem (Join-Path $pbRoot "pb_migrations") | ForEach-Object { $_.Name }

Write-Host "=== hooks on disk ==="
Get-ChildItem (Join-Path $pbRoot "pb_hooks") | ForEach-Object { $_.Name }

$travFields = Get-TripPlannerFieldNames $base $h "travelers"
$taskFields = Get-TripPlannerFieldNames $base $h "tasks"
$docFields = Get-TripPlannerFieldNames $base $h "documents"
Write-Host ("travelers has nationality=" + ($travFields -contains "nationality"))
Write-Host ("documents has issued_on=" + ($docFields -contains "issued_on"))
Write-Host ("tasks has authority=" + ($taskFields -contains "authority"))
Write-Host ("tasks has pack_version=" + ($taskFields -contains "pack_version"))
Write-Host ("tasks has detail=" + ($taskFields -contains "detail"))

$srcField = (Invoke-RestMethod -Uri "$base/api/collections/tasks" -Headers $h).fields |
  Where-Object { $_.name -eq "source" }
if ($srcField) {
  Write-Host ("tasks.source values=" + (($srcField.values) -join ","))
}

$audit = Get-TripPlannerPushTokenAudit $base $h "kelbyvp@gmail.com"
Write-Host ("push_tokens total=" + $audit.Total)
foreach ($t in $audit.Rows) {
  $line = "token id=" + $t.Id + " user=" + $t.User + " email=" + $t.Email + " enabled=" + $t.Enabled
  Write-Host $line
}
Write-Host ("non_kelby_enabled_tokens=" + $audit.NonKelby)

if (-not $SkipSeed) {
  Write-Host "=== seed Escape (live) ==="
  $env:TP_URL = $base
  $env:TP_ADMIN_EMAIL = $creds.Email
  $env:TP_ADMIN_PASSWORD = $creds.Password
  Push-Location $tools
  try {
    node ".\seed-escape-deadlines.mjs"
    if ($LASTEXITCODE -ne 0) { throw "seed-escape-deadlines.mjs exit $LASTEXITCODE" }
  } finally {
    Pop-Location
  }
}

Write-Host "=== entry task sample ==="
$filter = [uri]::EscapeDataString('source="entry"')
$tasks = Invoke-RestMethod -Uri "$base/api/collections/tasks/records?perPage=50&filter=$filter" -Headers $h
Write-Host ("entry_tasks total=" + $tasks.totalItems)
$entry = @($tasks.items | Select-Object -First 15)
foreach ($t in $entry) {
  Write-Host ("entry concern=" + $t.concern_key + " auth=" + $t.authority + " pack=" + $t.pack_version)
}

$etaBad = @($tasks.items | Where-Object {
  ($_.title -match "eTA") -and ($_.title -match "need|required")
})
Write-Host ("suspicious_eta_required_titles=" + $etaBad.Count)

if (-not ($travFields -contains "nationality")) { throw "migration 005 nationality missing" }
if (-not ($taskFields -contains "authority")) { throw "migration 005 authority missing" }
if ($nonKelby -gt 0) {
  Write-Host "FAIL: non-Kelby enabled push_tokens present; do not enable real FCM fan-out"
  exit 2
}

Write-Host "OPS_CLOSEOUT_OK"
exit 0
