# Register the dad2023 artwork worker as a Windows scheduled task.
# One pass per minute. Credentials from current User/Process env.
# ASCII only.
#
# Live generate uses sdxl-comfyui against local ComfyUI. --dry-run on the
# worker only skips writing client/assets/artwork and the fixture stamp;
# it still leases, renders, and approves. The fake provider is tests only.

param(
  [switch]$Restart
)

$ErrorActionPreference = "Stop"
$root = "D:\projects\tripplanner"
$taskName = "TripPlannerArtworkWorker"
$worker = Join-Path $root "tools\artwork-worker.mjs"

if (-not (Test-Path $worker)) {
  Write-Host "FAIL missing $worker"
  exit 1
}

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

$url = Get-TpEnv "TP_URL"
$email = Get-TpEnv "TP_WORKER_EMAIL"
$password = Get-TpEnv "TP_WORKER_PASSWORD"
if (-not $url -or -not $email -or -not $password) {
  Write-Host "FAIL TP_URL, TP_WORKER_EMAIL, and TP_WORKER_PASSWORD required"
  exit 1
}

$comfy = Get-TpEnv "TP_COMFY_URL"
if (-not $comfy) { $comfy = "http://127.0.0.1:8188" }

$node = (Get-Command node -ErrorAction SilentlyContinue).Source
if (-not $node) { $node = "C:\Program Files\nodejs\node.exe" }
if (-not (Test-Path $node)) {
  Write-Host "FAIL node not found"
  exit 1
}

$localDir = Join-Path $env:LOCALAPPDATA "TripPlanner"
if (-not (Test-Path $localDir)) {
  New-Item -ItemType Directory -Path $localDir -Force | Out-Null
}
$runner = Join-Path $localDir "run-artwork-worker.ps1"

$comfyLine = ""
if ($comfy) {
  $comfyLine = "`$env:TP_COMFY_URL = '$(Esc-Single $comfy)'"
}

@"
`$ErrorActionPreference = "Stop"
`$env:TP_URL = '$(Esc-Single $url)'
`$env:TP_WORKER_EMAIL = '$(Esc-Single $email)'
`$env:TP_WORKER_PASSWORD = '$(Esc-Single $password)'
$comfyLine
`$env:TP_COMFY_KEEP_RESIDENT = '1'
Set-Location '$root'
& '$node' '$worker' --max-images 20 --provider sdxl-comfyui --dry-run
exit `$LASTEXITCODE
"@ | Set-Content -Path $runner -Encoding ASCII

if ($Restart) {
  Stop-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
}

$action = New-ScheduledTaskAction `
  -Execute "powershell.exe" `
  -Argument "-NoProfile -ExecutionPolicy Bypass -File `"$runner`"" `
  -WorkingDirectory $root

$trigger = New-ScheduledTaskTrigger -Once -At (Get-Date) `
  -RepetitionInterval (New-TimeSpan -Minutes 1) `
  -RepetitionDuration ([TimeSpan]::FromDays(9999))

$settings = New-ScheduledTaskSettingsSet `
  -AllowStartIfOnBatteries `
  -DontStopIfGoingOnBatteries `
  -StartWhenAvailable `
  -MultipleInstances IgnoreNew `
  -ExecutionTimeLimit (New-TimeSpan -Minutes 20)

$principal = New-ScheduledTaskPrincipal `
  -UserId $env:USERNAME `
  -LogonType Interactive `
  -RunLevel Limited

Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger `
  -Settings $settings -Principal $principal -Force | Out-Null

Write-Host "Registered $taskName"
Get-ScheduledTask -TaskName $taskName | Format-List TaskName, State
Get-ScheduledTaskInfo -TaskName $taskName | Format-List LastRunTime, LastTaskResult, NextRunTime
