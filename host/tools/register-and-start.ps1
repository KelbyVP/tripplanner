# Register durable scheduled task and start TripPlanner PocketBase.
# Human entrypoint for the house server. Survives SSH session end.
# ASCII only for Windows PowerShell 5.1.
#
#   register-and-start.ps1           register task + start
#   register-and-start.ps1 -Restart  stop listener + restart task (hook reload)

param(
  [switch]$Restart
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
$root = Get-TripPlannerPbDir $topo
$port = [int]$topo.tripplanner_port
$healthPort = [int]$topo.health_tracker_port
$base = Get-TripPlannerProdBase $topo
$peer = Get-TripPlannerPeerHealth $topo
$taskName = "TripPlannerPocketBase"
$launcher = Join-TripPlannerPath $root "start-pocketbase.ps1"
$secretsHelper = Join-TripPlannerPath $root "secrets.ps1"
if (-not (Test-Path $secretsHelper)) {
  $secretsHelper = Join-Path $PSScriptRoot "secrets.ps1"
}
. $secretsHelper

if (-not (Test-Path $launcher)) { throw "missing $launcher" }

$exe = Join-TripPlannerPath $root "pocketbase.exe"
$data = Join-TripPlannerPath $root "pb_data"
if (-not (Test-Path $data)) { New-Item -ItemType Directory -Path $data -Force | Out-Null }

# Gap C16's residual: `serve` applies pending migrations, so this script has
# been the migration event. Refuse BEFORE anything below kills the listener -
# discovering a pending migration after the stop trades a healthy instance for
# the discovery, which is what the 2026-08-25 outage was.
#
# The documented order (docs/SESSION-HANDOFF-2026-08-25.md section 2) already
# runs migrate-up.mjs before this script, on a stopped service. A virgin box
# with no data.db refuses here for the same reason: migrate first, then start.
$serveGuard = Join-TripPlannerPath $root "pb-serve-guard.ps1"
if (-not (Test-Path $serveGuard)) {
  $serveGuard = Join-Path $PSScriptRoot "pb-serve-guard.ps1"
}
. $serveGuard
Assert-NoPendingMigrations -DataDir $data -MigrationsDir (Join-TripPlannerPath $root "pb_migrations")

if ($Restart) {
  # -Restart only restarts. If the task was never registered, Start-ScheduledTask
  # throws a raw "No MSFT_ScheduledTask objects found" under -ErrorAction Stop
  # and the script exits before the health check. Say what to do instead.
  if (-not (Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue)) {
    throw "Scheduled task '$taskName' is not registered. Run this script without -Restart first."
  }
  Write-Host "Restarting $taskName..."
  Stop-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
  Get-NetTCPConnection -LocalPort $port -State Listen -ErrorAction SilentlyContinue |
    ForEach-Object { Stop-Process -Id $_.OwningProcess -Force -ErrorAction SilentlyContinue }
  Start-Sleep -Seconds 2
  Start-ScheduledTask -TaskName $taskName
  Start-Sleep -Seconds 5
} else {
  $creds = Get-TripPlannerAdminCreds -Root $root
  Write-Host "Upserting superuser..."
  & $exe superuser upsert $creds.Email $creds.Password --dir $data
  if ($LASTEXITCODE -ne 0) { throw "superuser upsert failed" }

  Get-NetTCPConnection -LocalPort $port -State Listen -ErrorAction SilentlyContinue |
    ForEach-Object { Stop-Process -Id $_.OwningProcess -Force -ErrorAction SilentlyContinue }

  $action = New-ScheduledTaskAction `
    -Execute "powershell.exe" `
    -Argument "-NoProfile -ExecutionPolicy Bypass -File `"$launcher`"" `
    -WorkingDirectory $root

  $trigger = New-ScheduledTaskTrigger -AtStartup
  $settings = New-ScheduledTaskSettingsSet `
    -AllowStartIfOnBatteries `
    -DontStopIfGoingOnBatteries `
    -StartWhenAvailable `
    -RestartCount 3 `
    -RestartInterval (New-TimeSpan -Minutes 1) `
    -ExecutionTimeLimit ([TimeSpan]::Zero)

  $principal = New-ScheduledTaskPrincipal -UserId "SYSTEM" -LogonType ServiceAccount -RunLevel Highest

  Register-TripPlannerTask -TaskName $taskName -Action $action -Trigger $trigger `
    -Settings $settings -Principal $principal

  Write-Host "Starting task $taskName..."
  Start-ScheduledTask -TaskName $taskName
  Start-Sleep -Seconds 5
}

$okTrip = $false
try {
  $r = Invoke-WebRequest -Uri "$base/api/health" -UseBasicParsing -TimeoutSec 8
  Write-Host ("TripPlanner $port => " + $r.Content)
  $okTrip = $true
} catch {
  Write-Host ("TripPlanner $port FAIL: " + $_.Exception.Message)
}

try {
  $r2 = Invoke-WebRequest -Uri $peer -UseBasicParsing -TimeoutSec 5
  Write-Host ("HealthTracker $healthPort => " + $r2.Content)
} catch {
  Write-Host ("HealthTracker $healthPort WARN: " + $_.Exception.Message)
}

Get-NetTCPConnection -LocalPort $healthPort,$port -State Listen -ErrorAction SilentlyContinue |
  Format-Table LocalAddress, LocalPort, OwningProcess -AutoSize

Get-ScheduledTask -TaskName $taskName | Format-List TaskName, State

if (-not $okTrip) { exit 1 }
