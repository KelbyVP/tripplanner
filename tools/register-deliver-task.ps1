# Register daily FCM delivery as a Windows scheduled task on SERVER-2019.
# Runs 06:35 UTC after reminder eval cron (06:15).
# ASCII only.
param(
  [switch]$Restart,
  [switch]$PrintRunner
)

$ErrorActionPreference = "Stop"

function Get-TpEnv([string]$name) {
  $val = [Environment]::GetEnvironmentVariable($name, "Process")
  if (-not $val) {
    $val = [Environment]::GetEnvironmentVariable($name, "User")
  }
  return $val
}

function Esc-Single([string]$s) {
  if ($null -eq $s) { return "" }
  return ($s -replace "'", "''")
}

function New-DeliverRunner([string]$url) {
  return @"
`$ErrorActionPreference = "Stop"
`$root = "Z:\Dad\Coding\TripPlanner"
. (Join-Path `$root "pb\secrets.ps1")
`$creds = Get-TripPlannerAdminCreds -Root (Join-Path `$root "pb")
`$env:TP_URL = '$(Esc-Single $url)'
`$env:TP_ADMIN_EMAIL = `$creds.Email
`$env:TP_ADMIN_PASSWORD = `$creds.Password
`$env:FCM_SERVICE_ACCOUNT_PATH = Join-Path `$root "pb\firebase-service-account.json"
Set-Location `$root
# Prefer system node
`$node = (Get-Command node -ErrorAction SilentlyContinue).Source
if (-not `$node) { `$node = "C:\Program Files\nodejs\node.exe" }
& `$node (Join-Path `$root "tools\deliver-notices.mjs")
exit `$LASTEXITCODE
"@
}

$url = Get-TpEnv "TP_URL"
if (-not $url) { throw "TP_URL required" }

# PrintRunner emits the body so the suite does not register a task.
if ($PrintRunner) {
  [Console]::Out.Write((New-DeliverRunner $url))
  exit 0
}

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

if (-not (Test-Path (Join-Path $root "pb\firebase-service-account.json"))) {
  throw "missing firebase-service-account.json under $root\pb"
}
if (-not (Test-Path (Join-Path $root "tools\deliver-notices.mjs"))) {
  throw "missing deliver-notices.mjs"
}

# Task body: load admin creds, stamp the operator URL, run node deliver
New-DeliverRunner $url | Set-Content -Path $script -Encoding ASCII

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
