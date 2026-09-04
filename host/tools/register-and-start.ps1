# Register durable scheduled task and start TripPlanner PocketBase.
# Human entrypoint for SERVER-2019. Survives SSH session end.
# ASCII only for Windows PowerShell 5.1.
#
#   register-and-start.ps1           register task + start
#   register-and-start.ps1 -Restart  stop listener + restart task (hook reload)

param(
  [switch]$Restart
)

$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner\pb"
$taskName = "TripPlannerPocketBase"
$launcher = Join-Path $root "start-pocketbase.ps1"
$secretsHelper = Join-Path $root "secrets.ps1"
if (-not (Test-Path $secretsHelper)) {
  $secretsHelper = Join-Path $PSScriptRoot "secrets.ps1"
}
. $secretsHelper

if (-not (Test-Path $launcher)) { throw "missing $launcher" }

$exe = Join-Path $root "pocketbase.exe"
$data = Join-Path $root "pb_data"
if (-not (Test-Path $data)) { New-Item -ItemType Directory -Path $data -Force | Out-Null }

# Gap C16's residual: `serve` applies pending migrations, so this script has
# been the migration event. Refuse BEFORE anything below kills the listener -
# discovering a pending migration after the stop trades a healthy instance for
# the discovery, which is what the 2026-08-25 outage was.
#
# The documented order (docs/SESSION-HANDOFF-2026-08-25.md section 2) already
# runs migrate-up.mjs before this script, on a stopped service. A virgin box
# with no data.db refuses here for the same reason: migrate first, then start.
$serveGuard = Join-Path $root "pb-serve-guard.ps1"
if (-not (Test-Path $serveGuard)) {
  $serveGuard = Join-Path $PSScriptRoot "pb-serve-guard.ps1"
}
. $serveGuard
Assert-NoPendingMigrations -DataDir $data -MigrationsDir (Join-Path $root "pb_migrations")

if ($Restart) {
  # -Restart only restarts. If the task was never registered, Start-ScheduledTask
  # throws a raw "No MSFT_ScheduledTask objects found" under -ErrorAction Stop
  # and the script exits before the health check. Say what to do instead.
  if (-not (Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue)) {
    throw "Scheduled task '$taskName' is not registered. Run this script without -Restart first."
  }
  Write-Host "Restarting $taskName..."
  Stop-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
  Get-NetTCPConnection -LocalPort 8091 -State Listen -ErrorAction SilentlyContinue |
    ForEach-Object { Stop-Process -Id $_.OwningProcess -Force -ErrorAction SilentlyContinue }
  Start-Sleep -Seconds 2
  Start-ScheduledTask -TaskName $taskName
  Start-Sleep -Seconds 5
} else {
  $creds = Get-TripPlannerAdminCreds -Root $root
  Write-Host "Upserting superuser..."
  & $exe superuser upsert $creds.Email $creds.Password --dir $data
  if ($LASTEXITCODE -ne 0) { throw "superuser upsert failed" }

  Get-NetTCPConnection -LocalPort 8091 -State Listen -ErrorAction SilentlyContinue |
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

  Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger `
    -Settings $settings -Principal $principal -Force | Out-Null

  Write-Host "Starting task $taskName..."
  Start-ScheduledTask -TaskName $taskName
  Start-Sleep -Seconds 5
}

$ok8091 = $false
try {
  $r = Invoke-WebRequest -Uri "http://100.102.12.105:8091/api/health" -UseBasicParsing -TimeoutSec 8
  Write-Host ("TripPlanner 8091 => " + $r.Content)
  $ok8091 = $true
} catch {
  Write-Host ("TripPlanner 8091 FAIL: " + $_.Exception.Message)
}

try {
  $r2 = Invoke-WebRequest -Uri "http://127.0.0.1:8090/api/health" -UseBasicParsing -TimeoutSec 5
  Write-Host ("HealthTracker 8090 => " + $r2.Content)
} catch {
  Write-Host ("HealthTracker 8090 WARN: " + $_.Exception.Message)
}

Get-NetTCPConnection -LocalPort 8090,8091 -State Listen -ErrorAction SilentlyContinue |
  Format-Table LocalAddress, LocalPort, OwningProcess -AutoSize

Get-ScheduledTask -TaskName $taskName | Format-List TaskName, State

if (-not $ok8091) { exit 1 }
