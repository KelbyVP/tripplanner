# Brief 07 packing ops on SERVER-2019. ASCII only.
# Do not run against production from a feature worktree unless Kelby asks.
$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner"
$pbRoot = Join-Path $root "pb"
$tools = Join-Path $root "tools"
$base = "http://100.102.12.105:8091"

. (Join-Path $tools "secrets.ps1")
$creds = Get-TripPlannerAdminCreds -Root $pbRoot

Write-Host "=== health ==="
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

$col = Invoke-RestMethod -Uri "$base/api/collections/packing_plans" -Headers $h
Write-Host ("packing_plans id=" + $col.id)
$fields = @($col.fields | ForEach-Object { $_.name })
foreach ($need in @("trip", "traveler", "user_edited", "lines", "gaps")) {
  if (-not ($fields -contains $need)) { throw "packing_plans missing field $need" }
}

Write-Host "=== twin ==="
Push-Location $root
try {
  node ".\tools\sync-packing-climate.mjs"
  if ($LASTEXITCODE -ne 0) { throw "sync-packing-climate exit $LASTEXITCODE" }
} finally {
  Pop-Location
}

Write-Host "=== seed packing ==="
$env:TP_URL = $base
$env:TP_ADMIN_EMAIL = $creds.Email
$env:TP_ADMIN_PASSWORD = $creds.Password
Push-Location $tools
try {
  node ".\seed-escape-packing.mjs"
  if ($LASTEXITCODE -ne 0) { throw "seed-escape-packing exit $LASTEXITCODE" }
} finally {
  Pop-Location
}

$trips = Invoke-RestMethod -Uri "$base/api/collections/trips/records?perPage=20" -Headers $h
$escape = $null
foreach ($t in $trips.items) {
  if ($t.reservation -eq "65851725") { $escape = $t; break }
}
if (-not $escape) { throw "Escape trip missing" }

$plans = Invoke-RestMethod -Uri (
  "$base/api/collections/packing_plans/records?perPage=50&filter=" +
  [uri]::EscapeDataString('trip="' + $escape.id + '"')
) -Headers $h
Write-Host ("packing_plans=" + $plans.totalItems)
if ($plans.totalItems -lt 2) { throw "expected 2 packing_plans" }
$resolved = @{}
foreach ($p in @($plans.items)) {
  $gapCount = @($p.gaps).Count
  if ($gapCount -gt 0) {
    throw ("packing_plan " + $p.id + " has gaps; refuse without --force-pack")
  }
  foreach ($line in @($p.lines)) {
    if ($line.decision -and $line.decision -ne "include") { continue }
    foreach ($cid in @($line.covers_occasion_ids)) {
      if (-not $cid) { throw ("packing_plan " + $p.id + " empty cover id") }
      if ($resolved[$cid]) { continue }
      try {
        Invoke-RestMethod -Uri "$base/api/collections/occasions/records/$cid" -Headers $h | Out-Null
        $resolved[$cid] = $true
      } catch {
        throw ("packing_plan " + $p.id + " cover id does not resolve: " + $cid)
      }
    }
  }
}

$tasks = Invoke-RestMethod -Uri (
  "$base/api/collections/tasks/records?perPage=50&filter=" +
  [uri]::EscapeDataString('concern_key="trip:' + $escape.id + ':pack_suitcase"')
) -Headers $h
Write-Host ("pack_suitcase=" + $tasks.totalItems)
if ($tasks.totalItems -lt 1) { throw "pack_suitcase missing" }

Write-Host "=== Clint isolation ==="
$users = Invoke-RestMethod -Uri "$base/api/collections/users/records?perPage=200" -Headers $h
$clintUser = $null
foreach ($u in @($users.items)) {
  if ($u.email -match "clint") { $clintUser = $u; break }
}
if (-not $clintUser) { throw "Clint user missing" }

$scopeIds = @{}
foreach ($p in @($plans.items)) {
  $sid = [string]$p.scope
  if ($sid) { $scopeIds[$sid] = $true }
}
foreach ($sid in $scopeIds.Keys) {
  $sc = Invoke-RestMethod -Uri "$base/api/collections/scopes/records/$sid" -Headers $h
  $members = @($sc.members)
  if ($members -contains $clintUser.id) {
    throw ("Clint is a member of packing scope " + $sid)
  }
}

$clintPass = $env:TP_CLINT_PASSWORD
$clintEmail = $env:TP_CLINT_EMAIL
if (-not $clintEmail) { $clintEmail = $clintUser.email }
if ($clintPass) {
  $clintBody = @{ identity = $clintEmail; password = $clintPass } | ConvertTo-Json
  $clintAuth = Invoke-RestMethod -Uri "$base/api/collections/users/auth-with-password" `
    -Method POST -Body $clintBody -ContentType "application/json"
  $ch = @{ Authorization = $clintAuth.token }
  $clintList = Invoke-RestMethod -Uri (
    "$base/api/collections/packing_plans/records?perPage=50&filter=" +
    [uri]::EscapeDataString('trip="' + $escape.id + '"')
  ) -Headers $ch
  if (@($clintList.items).Count -gt 0) { throw "Clint listed a packing_plan" }
  $planId = @($plans.items)[0].id
  $getFailed = $false
  try {
    Invoke-RestMethod -Uri "$base/api/collections/packing_plans/records/$planId" -Headers $ch | Out-Null
  } catch {
    $getFailed = $true
  }
  if (-not $getFailed) { throw "Clint getOne packing_plan succeeded" }
}

Write-Host "OPS_BRIEF07_OK"
exit 0
