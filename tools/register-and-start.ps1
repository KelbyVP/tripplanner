# Register a durable scheduled task and start TripPlanner PocketBase.
# Survives SSH session end (unlike Start-Process under OpenSSH Job Object).
# ASCII only for Windows PowerShell 5.1.

$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner\pb"
$taskName = "TripPlannerPocketBase"
$launcher = Join-Path $root "start-pocketbase.ps1"

if (-not (Test-Path $launcher)) { throw "missing $launcher" }

# Ensure superuser exists before serve (no installer browser).
$exe = Join-Path $root "pocketbase.exe"
$data = Join-Path $root "pb_data"
if (-not (Test-Path $data)) { New-Item -ItemType Directory -Path $data -Force | Out-Null }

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

Write-Host "Upserting superuser..."
& $exe superuser upsert $AdminEmail $AdminPassword --dir $data
if ($LASTEXITCODE -ne 0) { throw "superuser upsert failed" }

# Kill any leftover listener so the task binds cleanly.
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
