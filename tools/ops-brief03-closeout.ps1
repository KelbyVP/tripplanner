# Brief 03 ops close-out checks on SERVER-2019.
# ASCII only. Full paths. Does not send FCM.
param(
  [switch]$SkipSeed
)

$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner"
$pbRoot = Join-Path $root "pb"
$tools = Join-Path $root "tools"
$base = "http://100.102.12.105:8091"

. (Join-Path $tools "secrets.ps1")
$creds = Get-TripPlannerAdminCreds -Root $pbRoot

Write-Host "=== migrations on disk ==="
Get-ChildItem (Join-Path $pbRoot "pb_migrations") | ForEach-Object { $_.Name }

Write-Host "=== hooks on disk ==="
Get-ChildItem (Join-Path $pbRoot "pb_hooks") | ForEach-Object { $_.Name }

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

function Field-Names($collection) {
  $c = Invoke-RestMethod -Uri "$base/api/collections/$collection" -Headers $h
  @($c.fields | ForEach-Object { $_.name })
}

$travFields = Field-Names "travelers"
$taskFields = Field-Names "tasks"
$docFields = Field-Names "documents"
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

$tok = Invoke-RestMethod -Uri "$base/api/collections/push_tokens/records?perPage=200" -Headers $h
Write-Host ("push_tokens total=" + $tok.totalItems)
$users = Invoke-RestMethod -Uri "$base/api/collections/users/records?perPage=200" -Headers $h
$userMap = @{}
foreach ($u in $users.items) { $userMap[$u.id] = $u.email }

$nonKelby = 0
foreach ($t in $tok.items) {
  $email = $userMap[$t.user]
  if (-not $email) { $email = "?" }
  $line = "token id=" + $t.id + " user=" + $t.user + " email=" + $email + " enabled=" + $t.enabled
  Write-Host $line
  if ($email -notmatch "kelbyvp@gmail.com" -and $t.enabled -ne $false -and $t.enabled -ne 0) {
    $nonKelby++
  }
}
Write-Host ("non_kelby_enabled_tokens=" + $nonKelby)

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
