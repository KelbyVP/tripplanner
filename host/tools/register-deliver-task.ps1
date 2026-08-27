# Register daily FCM delivery as a Windows scheduled task on SERVER-2019.
# Runs 06:35 UTC after reminder eval cron (06:15).
# ASCII only.
param(
  [switch]$Restart
)

$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner"
$taskName = "TripPlannerDeliverNotices"

# The task body is generated, so it belongs in a runtime directory, not in the
# source tree (gap C10). ProgramData, not LOCALAPPDATA: the task principal is
# SYSTEM, and ProgramData is machine-wide.
$runRoot = Join-Path $env:ProgramData "TripPlanner"
if (-not (Test-Path $runRoot)) {
  New-Item -ItemType Directory -Path $runRoot -Force | Out-Null
}
$script = Join-Path $runRoot "run-deliver-notices.ps1"

if (-not (Test-Path (Join-Path $root "host\firebase-service-account.json"))) {
  throw "missing firebase-service-account.json under $root\pb"
}
if (-not (Test-Path (Join-Path $root "host\tools\deliver-notices.mjs"))) {
  throw "missing deliver-notices.mjs"
}

# Task body: load admin creds, set env, run node deliver
@'
$ErrorActionPreference = "Stop"
$root = "Z:\Dad\Coding\TripPlanner"
. (Join-Path $root "pb\secrets.ps1")
$creds = Get-TripPlannerAdminCreds -Root (Join-Path $root "host")
if (-not $env:TP_URL) { $env:TP_URL = "http://100.102.12.105:8091" }
$env:TP_ADMIN_EMAIL = $creds.Email
$env:TP_ADMIN_PASSWORD = $creds.Password
$env:FCM_SERVICE_ACCOUNT_PATH = Join-Path $root "host\firebase-service-account.json"
Set-Location $root
# Prefer system node
$node = (Get-Command node -ErrorAction SilentlyContinue).Source
if (-not $node) { $node = "C:\Program Files\nodejs\node.exe" }
& $node (Join-Path $root "host\tools\deliver-notices.mjs")
exit $LASTEXITCODE
'@ | Set-Content -Path $script -Encoding ASCII

if ($Restart) {
  Stop-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
}

$action = New-ScheduledTaskAction `
  -Execute "powershell.exe" `
  -Argument "-NoProfile -ExecutionPolicy Bypass -File `"$script`"" `
  -WorkingDirectory $root

# 06:35 UTC daily. On Windows, use server local time: SERVER-2019 is often Pacific.
# Use At 23:35 local if server is UTC-7 (06:35 UTC), else document.
# Safer: run every day at 23:35 local (PDT = 06:35 UTC).
$trigger = New-ScheduledTaskTrigger -Daily -At "11:35PM"
$settings = New-ScheduledTaskSettingsSet `
  -AllowStartIfOnBatteries `
  -DontStopIfGoingOnBatteries `
  -StartWhenAvailable `
  -ExecutionTimeLimit (New-TimeSpan -Minutes 30)
$principal = New-ScheduledTaskPrincipal -UserId "SYSTEM" -LogonType ServiceAccount -RunLevel Highest

Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger `
  -Settings $settings -Principal $principal -Force | Out-Null

Write-Host "Registered $taskName"
Get-ScheduledTask -TaskName $taskName | Format-List TaskName, State
# One-shot run now for proof
Start-ScheduledTask -TaskName $taskName
Start-Sleep -Seconds 8
Write-Host "Started once for proof"
Get-ScheduledTaskInfo -TaskName $taskName | Format-List LastRunTime, LastTaskResult
