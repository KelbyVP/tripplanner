# Register a dad2023 asset worker as a Windows scheduled task.
# One pass per minute. Credentials from current User/Process env. ASCII only.
#
# WHY THIS EXISTS
# ---------------
# register-artwork-worker.ps1 and register-caption-worker.ps1 ran about 90
# percent identical: the same env lookups, the same node discovery, the same
# generated runner, and byte-for-byte the same trigger, settings and principal.
# The second was hand-copied from the first, so a fix to the trigger or to the
# execution time limit could land on one and not the other, silently. That is
# the drift class invariant I3 exists to close, and export-name parity cannot
# see it because PowerShell has no export table. The mechanics live here once;
# each worker's script passes only what genuinely differs.
#
# Registers a scheduled task on THIS machine. It never touches :8091.
param(
  [Parameter(Mandatory = $true)][string]$TaskName,
  # Repo-relative, e.g. host\tools\artwork-worker.mjs
  [Parameter(Mandatory = $true)][string]$WorkerScript,
  # File name only; it is written under %LOCALAPPDATA%\TripPlanner.
  [Parameter(Mandatory = $true)][string]$RunnerName,
  [Parameter(Mandatory = $true)][string[]]$WorkerArgs,
  # "NAME=fallback" pairs. The runner gets the Process/User value when set,
  # the fallback otherwise. Artwork uses this for TP_COMFY_URL.
  [string[]]$ExtraEnv = @(),
  [switch]$Restart,
  # Where the runner and its password file go. Tests pass a temp folder so
  # they never overwrite the real runner.
  [string]$LocalDir = "",
  # Write the runner and password file only; do not touch Task Scheduler.
  [switch]$NoRegister
)

$ErrorActionPreference = "Stop"
$root = "D:\projects\tripplanner"
$worker = Join-Path $root $WorkerScript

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

$node = (Get-Command node -ErrorAction SilentlyContinue).Source
if (-not $node) { $node = "C:\Program Files\nodejs\node.exe" }
if (-not (Test-Path $node)) {
  Write-Host "FAIL node not found"
  exit 1
}

$localDir = $LocalDir
if (-not $localDir) { $localDir = Join-Path $env:LOCALAPPDATA "TripPlanner" }
if (-not (Test-Path $localDir)) {
  New-Item -ItemType Directory -Path $localDir -Force | Out-Null
}
$runner = Join-Path $localDir $RunnerName

# The password never goes into the runner. It is stored with Windows DPAPI
# (ProtectedData, CurrentUser scope), so only this Windows user on this
# machine can read it back; the runner decrypts it at run time. .NET is used
# directly rather than ConvertTo-SecureString so a pwsh-polluted PSModulePath
# cannot break it.
Add-Type -AssemblyName System.Security
$credFile = Join-Path $localDir ($TaskName + ".password.dpapi")
$blob = [System.Security.Cryptography.ProtectedData]::Protect(
  [System.Text.Encoding]::UTF8.GetBytes($password), $null,
  [System.Security.Cryptography.DataProtectionScope]::CurrentUser)
[System.IO.File]::WriteAllText($credFile, [Convert]::ToBase64String($blob), (New-Object System.Text.UTF8Encoding $false))
$password = $null

$extraLines = @()
foreach ($pair in $ExtraEnv) {
  $split = $pair.IndexOf("=")
  if ($split -lt 1) {
    Write-Host "FAIL -ExtraEnv wants NAME=fallback, got $pair"
    exit 1
  }
  $envName = $pair.Substring(0, $split)
  $envValue = Get-TpEnv $envName
  if (-not $envValue) { $envValue = $pair.Substring($split + 1) }
  if ($envValue) {
    $extraLines += ("`$env:" + $envName + " = '" + (Esc-Single $envValue) + "'")
  }
}
$extraBlock = ($extraLines -join "`r`n")

$quoted = @()
foreach ($a in $WorkerArgs) { $quoted += ("'" + (Esc-Single $a) + "'") }
$argLine = ($quoted -join " ")

@"
`$ErrorActionPreference = "Stop"
`$env:TP_URL = '$(Esc-Single $url)'
`$env:TP_WORKER_EMAIL = '$(Esc-Single $email)'
Add-Type -AssemblyName System.Security
`$tpBlob = [Convert]::FromBase64String([System.IO.File]::ReadAllText('$(Esc-Single $credFile)').Trim())
`$env:TP_WORKER_PASSWORD = [System.Text.Encoding]::UTF8.GetString([System.Security.Cryptography.ProtectedData]::Unprotect(`$tpBlob, `$null, [System.Security.Cryptography.DataProtectionScope]::CurrentUser))
$extraBlock
Set-Location '$root'
& '$node' '$worker' $argLine
exit `$LASTEXITCODE
"@ | Set-Content -Path $runner -Encoding ASCII

if ($NoRegister) {
  Write-Host "Wrote $runner (password in $credFile); not registered"
  exit 0
}

if ($Restart) {
  Stop-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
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

Register-ScheduledTask -TaskName $TaskName -Action $action -Trigger $trigger `
  -Settings $settings -Principal $principal -Force | Out-Null

Write-Host "Registered $TaskName"
Get-ScheduledTask -TaskName $TaskName | Format-List TaskName, State
Get-ScheduledTaskInfo -TaskName $TaskName | Format-List LastRunTime, LastTaskResult, NextRunTime
