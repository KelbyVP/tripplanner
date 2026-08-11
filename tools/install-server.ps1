# install-server.ps1 — one-shot: ensure superuser exists, start TripPlanner PB.
# Creates superuser BEFORE serve so the installer browser never opens.

param(
  [string]$AdminEmail = "admin@tripplanner.local",
  [string]$AdminPassword = "ChangeMe-TripPlanner-8091!",
  [switch]$Start
)

$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner\pb"
$exe  = Join-Path $root "pocketbase.exe"
$data = Join-Path $root "pb_data"

if (-not (Test-Path $exe)) { throw "missing $exe" }
if (-not (Test-Path $data)) { New-Item -ItemType Directory -Path $data -Force | Out-Null }

Write-Host "Upserting superuser (before serve)..."
& $exe superuser upsert $AdminEmail $AdminPassword --dir $data
if ($LASTEXITCODE -ne 0) { throw "superuser upsert failed" }

if ($Start) {
  $existing = Get-NetTCPConnection -LocalPort 8091 -State Listen -ErrorAction SilentlyContinue
  if ($existing) {
    Write-Host "Port 8091 already listening"
  } else {
    Write-Host "Starting PocketBase on 100.102.12.105:8091"
    $a = @(
      "serve"
      "--http=100.102.12.105:8091"
      "--dir=$data"
      "--migrationsDir=$root\pb_migrations"
      "--hooksDir=$root\pb_hooks"
    )
    Start-Process -FilePath $exe -ArgumentList $a -WorkingDirectory $root -WindowStyle Hidden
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
  try {
    $tp2 = Invoke-WebRequest -Uri "http://127.0.0.1:8091/api/health" -UseBasicParsing -TimeoutSec 5
    Write-Host ("TripPlanner 8091 localhost => " + $tp2.Content)
  } catch {
    Write-Host ("TripPlanner 8091 not healthy: " + $_.Exception.Message)
  }
}
