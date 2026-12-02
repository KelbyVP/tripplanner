# Brief 04 cash ops close-out on the house server.
# ASCII only. Full paths. Seeds Escape cash plans + K21 cutover.
$ErrorActionPreference = "Stop"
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

Write-Host "=== hooks include cash ==="
$need = @(
  "cash/cash_planner_lib.js",
  "cash_defaults_pack.js",
  "shared/prompt_bundle_lib.js",
  "reminders/task_cutover_lib.js"
)
foreach ($n in $need) {
  $p = Join-Path $pbRoot "pb_hooks\$n"
  if (-not (Test-Path $p)) { throw "missing hook $p" }
  Write-Host "ok $n"
}

$cpFields = Get-TripPlannerFieldNames $base $h "cash_plans"
$exFields = Get-TripPlannerFieldNames $base $h "expenses"
Write-Host ("cash_plans has party_size=" + ($cpFields -contains "party_size"))
Write-Host ("cash_plans has user_edited=" + ($cpFields -contains "user_edited"))
Write-Host ("expenses has payment_method=" + ($exFields -contains "payment_method"))
if (-not ($cpFields -contains "party_size")) { throw "migration 007 missing on cash_plans" }
if (-not ($exFields -contains "payment_method")) { throw "migration 007 missing on expenses" }

$audit = Get-TripPlannerPushTokenAudit $base $h "kelby"
Write-Host ("push_tokens total=" + $audit.Total)
foreach ($t in $audit.Rows) {
  Write-Host ("token email=" + $t.Email + " enabled=" + $t.Enabled)
}
Write-Host ("non_kelby_enabled_tokens=" + $audit.NonKelby)

Write-Host "=== seed Escape (cash + entry + absolute) ==="
$env:TP_URL = $base
$env:TP_ADMIN_EMAIL = $creds.Email
$env:TP_ADMIN_PASSWORD = $creds.Password
# cash_order fire = start-17d ~ 2026-09-09; force due so cutover/privacy can be verified now
$env:ESCAPE_EVAL_TODAY = "2026-09-10"
Push-Location $tools
try {
  node ".\seed-escape-deadlines.mjs"
  if ($LASTEXITCODE -ne 0) { throw "seed-escape-deadlines.mjs exit $LASTEXITCODE" }
} finally {
  Pop-Location
  Remove-Item Env:ESCAPE_EVAL_TODAY -ErrorAction SilentlyContinue
}

Write-Host "=== cash_order tasks ==="
$filter = [uri]::EscapeDataString('concern_key ~ "cash_order"')
$tasks = Invoke-RestMethod -Uri "$base/api/collections/tasks/records?perPage=50&filter=$filter" -Headers $h
Write-Host ("cash_order_tasks total=" + $tasks.totalItems)

# Resolve trip primary scope and couple scopes for privacy check
$trips = Invoke-RestMethod -Uri "$base/api/collections/trips/records?perPage=20" -Headers $h
$escape = $null
foreach ($t in $trips.items) {
  if ($t.reservation -eq "65851725") { $escape = $t; break }
}
if (-not $escape) { throw "Escape trip not found" }
$tripPrimary = $escape.scope
$amountOnPrimary = 0
$amountOnOther = 0
foreach ($task in $tasks.items) {
  $detail = [string]$task.detail
  $hasAmt = $detail -match "(CAD|EUR|GBP|USD)\s*\d+"
  Write-Host ("task id=" + $task.id + " scope=" + $task.scope + " hasAmt=" + $hasAmt)
  if ($hasAmt -and $task.scope -eq $tripPrimary) { $amountOnPrimary++ }
  if ($hasAmt -and $task.scope -ne $tripPrimary) { $amountOnOther++ }
}
Write-Host ("amount_on_trip_primary=" + $amountOnPrimary)
Write-Host ("amount_on_non_primary=" + $amountOnOther)

$plans = Invoke-RestMethod -Uri "$base/api/collections/cash_plans/records?perPage=50&filter=$([uri]::EscapeDataString('trip="' + $escape.id + '"'))" -Headers $h
Write-Host ("cash_plans for escape=" + $plans.totalItems)

if ($amountOnPrimary -gt 0) {
  throw "FAIL: amount-bearing cash_order still on trip primary scope"
}
if ($amountOnOther -lt 1) {
  throw "FAIL: expected amount-bearing cash_order on bank-order scope"
}
if ($nonKelby -gt 0) {
  Write-Host "WARN: non-Kelby enabled push_tokens present"
  exit 2
}

Write-Host "OPS_BRIEF04_OK"
exit 0
