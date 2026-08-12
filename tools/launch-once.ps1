# Launch TripPlanner PocketBase once (detached). ASCII only for PS 5.1.
$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner\pb"
$exe = Join-Path $root "pocketbase.exe"
$data = Join-Path $root "pb_data"
if (-not (Test-Path $data)) { New-Item -ItemType Directory -Path $data -Force | Out-Null }

# Kill any existing listener on 8091
Get-NetTCPConnection -LocalPort 8091 -State Listen -ErrorAction SilentlyContinue |
  ForEach-Object { Stop-Process -Id $_.OwningProcess -Force -ErrorAction SilentlyContinue }
Start-Sleep -Milliseconds 500

$args = @(
  "serve"
  "--http=100.102.12.105:8091"
  "--dir=$data"
  "--migrationsDir=$root\pb_migrations"
  "--hooksDir=$root\pb_hooks"
)
Start-Process -FilePath $exe -ArgumentList $args -WorkingDirectory $root -WindowStyle Hidden
Start-Sleep -Seconds 3

$ok8091 = $false
try {
  $r = Invoke-WebRequest -Uri "http://100.102.12.105:8091/api/health" -UseBasicParsing -TimeoutSec 5
  Write-Host ("TripPlanner 8091 => " + $r.Content)
  $ok8091 = $true
} catch {
  Write-Host ("TripPlanner 8091 FAIL: " + $_.Exception.Message)
}

try {
  $r2 = Invoke-WebRequest -Uri "http://127.0.0.1:8090/api/health" -UseBasicParsing -TimeoutSec 5
  Write-Host ("HealthTracker 8090 => " + $r2.Content)
} catch {
  Write-Host ("HealthTracker 8090 FAIL: " + $_.Exception.Message)
}

Get-NetTCPConnection -LocalPort 8090,8091 -State Listen -ErrorAction SilentlyContinue |
  Format-Table LocalAddress, LocalPort, OwningProcess -AutoSize

if (-not $ok8091) { exit 1 }
