# Brief 04 cash ops close-out on SERVER-2019.
# ASCII only. Full paths. Seeds Escape cash plans + K21 cutover.
$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner"
$pbRoot = Join-Path $root "host"
$tools = Join-Path $root "tools"
$base = "http://100.102.12.105:8091"

. (Join-Path $tools "secrets.ps1")
$creds = Get-TripPlannerAdminCreds -Root $pbRoot

Write-Host "=== migrations on disk ==="
Get-ChildItem (Join-Path $pbRoot "pb_migrations") | ForEach-Object { $_.Name }

Write-Host "=== hooks include cash ==="
$need = @(
  "cash_planner_lib.js",
  "cash_defaults_pack.js",
  "prompt_bundle_lib.js",
  "task_cutover_lib.js"
)
foreach ($n in $need) {
  $p = Join-Path $pbRoot "pb_hooks\$n"
  if (-not (Test-Path $p)) { throw "missing hook $p" }
  Write-Host "ok $n"
}

$tp = Invoke-RestMethod -Uri "$base/api/health"
Write-Host ("tripplanner " + ($tp | ConvertTo-Json -Compress))
try {
  $ht = Invoke-RestMethod -Uri "http://127.0.0.1:8090/api/health"
  Write-Host ("health_tracker " + ($ht | ConvertTo-Json -Compress))
} catch {
  Write-Host ("health_tracker WARN: " + $_.Exception.Message)
}

$body = @{ identity = $creds.Email; password = $creds.Password } | ConvertTo-Json
$auth = Invoke-RestMethod -Uri "$base/api/collections/_superusers/auth-with-password" `
  -Method POST -Body $body -ContentType "application/json"
$h = @{ Authorization = $auth.token }

function Field-Names($collection) {
  $c = Invoke-RestMethod -Uri "$base/api/collections/$collection" -Headers $h
  @($c.fields | ForEach-Object { $_.name })
}

$cpFields = Field-Names "cash_plans"
$exFields = Field-Names "expenses"
Write-Host ("cash_plans has party_size=" + ($cpFields -contains "party_size"))
Write-Host ("cash_plans has user_edited=" + ($cpFields -contains "user_edited"))
Write-Host ("expenses has payment_method=" + ($exFields -contains "payment_method"))
if (-not ($cpFields -contains "party_size")) { throw "migration 007 missing on cash_plans" }
if (-not ($exFields -contains "payment_method")) { throw "migration 007 missing on expenses" }

$tok = Invoke-RestMethod -Uri "$base/api/collections/push_tokens/records?perPage=200" -Headers $h
$users = Invoke-RestMethod -Uri "$base/api/collections/users/records?perPage=200" -Headers $h
$userMap = @{}
foreach ($u in $users.items) { $userMap[$u.id] = $u.email }
$nonKelby = 0
Write-Host ("push_tokens total=" + $tok.totalItems)
foreach ($t in $tok.items) {
  $email = $userMap[$t.user]
  if (-not $email) { $email = "?" }
  Write-Host ("token email=" + $email + " enabled=" + $t.enabled)
  if ($email -notmatch "kelby" -and $t.enabled -ne $false -and $t.enabled -ne 0) {
    $nonKelby++
  }
}
Write-Host ("non_kelby_enabled_tokens=" + $nonKelby)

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
