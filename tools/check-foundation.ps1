# Confirm TripPlanner foundation API is up with schema.
# Credentials: env or pb-superuser.secrets.json next to this script.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$base = "http://100.102.12.105:8091"

$AdminEmail = $env:TP_ADMIN_EMAIL
$AdminPassword = $env:TP_ADMIN_PASSWORD
$secretsPath = Join-Path $root "pb-superuser.secrets.json"
if (-not $AdminEmail -or -not $AdminPassword) {
  if (Test-Path $secretsPath) {
    $sec = Get-Content $secretsPath -Raw | ConvertFrom-Json
    $AdminEmail = $sec.email
    $AdminPassword = $sec.password
  }
}
if (-not $AdminEmail -or -not $AdminPassword) {
  throw "Set TP_ADMIN_EMAIL/TP_ADMIN_PASSWORD or create $secretsPath"
}

$body = @{ identity = $AdminEmail; password = $AdminPassword } | ConvertTo-Json
$auth = Invoke-RestMethod -Uri "$base/api/collections/_superusers/auth-with-password" `
  -Method POST -Body $body -ContentType "application/json"
$cols = Invoke-RestMethod -Uri "$base/api/collections?perPage=200" `
  -Headers @{ Authorization = $auth.token }
$items = @($cols.items | Where-Object { -not $_.name.StartsWith("_") -and $_.type -ne "view" })
Write-Host ("collections " + $items.Count)
Write-Host (($items | ForEach-Object { $_.name } | Sort-Object) -join ", ")

$ht = Invoke-RestMethod -Uri "http://127.0.0.1:8090/api/health"
Write-Host ("health_tracker " + ($ht | ConvertTo-Json -Compress))

$tp = Invoke-RestMethod -Uri "$base/api/health"
Write-Host ("tripplanner " + ($tp | ConvertTo-Json -Compress))

Get-ScheduledTask -TaskName "TripPlannerPocketBase" -ErrorAction SilentlyContinue |
  Format-List TaskName, State

if ($items.Count -lt 25) { exit 1 }
