# install-server.ps1 — ensure superuser exists, start TripPlanner PB on SERVER-2019.
# Superuser credentials: env TP_ADMIN_EMAIL / TP_ADMIN_PASSWORD, or
# Z:\Dad\Coding\TripPlanner\pb\pb-superuser.secrets.json (gitignored).

param([switch]$Start)

$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner\pb"
$exe  = Join-Path $root "pocketbase.exe"
$data = Join-Path $root "pb_data"
$secretsPath = Join-Path $root "pb-superuser.secrets.json"

if (-not (Test-Path $exe)) { throw "missing $exe" }
if (-not (Test-Path $data)) { New-Item -ItemType Directory -Path $data -Force | Out-Null }

$AdminEmail = $env:TP_ADMIN_EMAIL
$AdminPassword = $env:TP_ADMIN_PASSWORD
if (-not $AdminEmail -or -not $AdminPassword) {
  if (Test-Path $secretsPath) {
    $sec = Get-Content $secretsPath -Raw | ConvertFrom-Json
    $AdminEmail = $sec.email
    $AdminPassword = $sec.password
  }
}
if (-not $AdminEmail -or -not $AdminPassword) {
  throw "Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD, or create $secretsPath with {email,password}"
}

Write-Host "Upserting superuser (before serve)..."
& $exe superuser upsert $AdminEmail $AdminPassword --dir $data
if ($LASTEXITCODE -ne 0) { throw "superuser upsert failed" }

if ($Start) {
  $existing = Get-NetTCPConnection -LocalPort 8091 -State Listen -ErrorAction SilentlyContinue
  if ($existing) {
    Write-Host "Port 8091 already listening"
  } else {
    Write-Host "Starting PocketBase on 100.102.12.105:8091"
    $arg = "serve --http=100.102.12.105:8091 --dir=$data --migrationsDir=$root\pb_migrations --hooksDir=$root\pb_hooks"
    cmd /c "start /B `"$exe`" $arg"
    Start-Sleep -Seconds 3
  }
}

try {
  $ht = Invoke-WebRequest -Uri "http://127.0.0.1:8090/api/health" -UseBasicParsing -TimeoutSec 5
  Write-Host ("Health tracker 8090 => " + $ht.Content)
} catch {
  Write-Host ("WARN health tracker 8090: " + $_.Exception.Message)
}

try {
  $tp = Invoke-WebRequest -Uri "http://100.102.12.105:8091/api/health" -UseBasicParsing -TimeoutSec 5
  Write-Host ("TripPlanner 8091 => " + $tp.Content)
} catch {
  Write-Host ("TripPlanner 8091 not healthy: " + $_.Exception.Message)
}
