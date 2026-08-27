# Brief 05 timeline ops on SERVER-2019. ASCII only.
$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner"
$pbRoot = Join-Path $root "host"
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

$occCol = Invoke-RestMethod -Uri "$base/api/collections/occasions" -Headers $h
$occFields = @($occCol.fields | ForEach-Object { $_.name })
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
