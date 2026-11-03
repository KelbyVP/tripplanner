# Register a dad2023 asset worker as a Windows scheduled task.
# One pass per minute. TP_URL/TP_WORKER_EMAIL from env; password from a prompt or stdin. ASCII only.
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
#
# RUN IT AS THE TASK'S ACCOUNT
# ----------------------------
# The worker password is stored with Windows DPAPI in CurrentUser scope, and
# the task runs as $env:USERNAME with an Interactive, non-elevated logon. Only
# the Windows account that ran this script can decrypt it. So run it logged on
# as the account the task should run as, NOT elevated as another admin, and do
# not change the task to another account, S4U or a stored-password logon
# afterwards: the runner would fail to decrypt (it fails closed and node never
# starts). No DPAPI entropy is used: any process running as that account can
# decrypt the file, which is the same trust boundary as CurrentUser scope.
#
# THE PASSWORD
# ------------
# It is never read from the environment. It comes from a prompt
# (Read-Host -AsSecureString) or, with -PasswordStdin, from the first line of
# stdin. The script refuses to run while a User-scope TP_WORKER_PASSWORD
# exists (HKCU\Environment is plain text); remove it first with
#   [Environment]::SetEnvironmentVariable('TP_WORKER_PASSWORD', $null, 'User')
#
# OLD PLAINTEXT RUNNERS
# ---------------------
# Runners written before DPAPI held the password in clear text. Every run
# moves any file in the runner folder that still assigns TP_WORKER_PASSWORD
# a literal into <Root>\_work\worker-runner-backup\<stamp>\ (gitignored), so
# nothing plaintext is left in %LOCALAPPDATA%. -CleanupOnly does only that.
#
# NO HARD TIME LIMITS
# -------------------
# -ExecutionTimeLimit defaults to PT0S (no limit) and -RepetitionDuration to
# empty (repeat indefinitely). Pass ISO 8601 durations to set either.
param(
  [Parameter(Mandatory = $true)][string]$TaskName,
  # Repo-relative, e.g. host\tools\artwork-worker.mjs
  [string]$WorkerScript = "",
  # File name only; it is written under %LOCALAPPDATA%\TripPlanner.
  [string]$RunnerName = "",
  [string[]]$WorkerArgs = @(),
  # "NAME=fallback" pairs. The runner gets the Process/User value when set,
  # the fallback otherwise. Artwork uses this for TP_COMFY_URL.
  [string[]]$ExtraEnv = @(),
  [switch]$Restart,
  # The checkout the task runs from. Defaults to the checkout this script is
  # in. Tests pass a temp folder so they never touch the live checkout.
  [string]$Root = "",
  # Where the runner and its password file go. Tests pass a temp folder so
  # they never overwrite the real runner.
  [string]$LocalDir = "",
  # Where old plaintext runners are moved. Defaults to <Root>\_work\worker-runner-backup.
  [string]$BackupDir = "",
  # Read the password from the first line of stdin instead of prompting.
  [switch]$PasswordStdin,
  [string]$ExecutionTimeLimit = "PT0S",
  [string]$RepetitionDuration = "",
  # Write the runner and password file only; do not touch Task Scheduler.
  [switch]$NoRegister,
  # Print the trigger and settings as JSON; write and register nothing.
  [switch]$PrintOnly,
  # Only move old plaintext runners to the backup folder.
  [switch]$CleanupOnly,
  # Which environment scope is checked for a plaintext TP_WORKER_PASSWORD.
  # Always User in real use; tests pass Process.
  [ValidateSet("User", "Process")][string]$PlaintextEnvScope = "User"
)

$ErrorActionPreference = "Stop"
if (-not $Root) { $Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot) }
if (-not [System.IO.Path]::IsPathRooted($Root)) {
  Write-Host "FAIL -Root must be an absolute path"
  exit 1
}
$root = [System.IO.Path]::GetFullPath($Root).TrimEnd('\')
$localDir = $LocalDir
if (-not $localDir) { $localDir = Join-Path $env:LOCALAPPDATA "TripPlanner" }
$backupDir = $BackupDir
if (-not $backupDir) { $backupDir = Join-Path $root "_work\worker-runner-backup" }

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

function Move-PlaintextRunners {
  if (-not (Test-Path -LiteralPath $localDir)) { return 0 }
  $hits = @(Get-ChildItem -LiteralPath $localDir -File -Force | Where-Object {
      $_.Length -lt 1MB -and (Select-String -LiteralPath $_.FullName -Pattern "TP_WORKER_PASSWORD\s*=\s*['""]" -Quiet)
    })
  if ($hits.Count -eq 0) { return 0 }
  $dest = Join-Path $backupDir (Get-Date -Format "yyyyMMdd-HHmmss")
  New-Item -ItemType Directory -Path $dest -Force | Out-Null
  foreach ($h in $hits) {
    Move-Item -LiteralPath $h.FullName -Destination (Join-Path $dest $h.Name) -Force
    Write-Host ("Moved plaintext runner {0} to {1}" -f $h.Name, $dest)
  }
  return $hits.Count
}

function To-Span([string]$iso, [string]$what) {
  try { return [System.Xml.XmlConvert]::ToTimeSpan($iso) } catch {
    Write-Host "FAIL $what must be an ISO 8601 duration such as PT0S, got $iso"
    exit 1
  }
}
$limit = To-Span $ExecutionTimeLimit "-ExecutionTimeLimit"

function New-WorkerTrigger {
  if ($RepetitionDuration) {
    return New-ScheduledTaskTrigger -Once -At (Get-Date) `
      -RepetitionInterval (New-TimeSpan -Minutes 1) `
      -RepetitionDuration (To-Span $RepetitionDuration "-RepetitionDuration")
  }
  # No -RepetitionDuration: repeat indefinitely.
  return New-ScheduledTaskTrigger -Once -At (Get-Date) -RepetitionInterval (New-TimeSpan -Minutes 1)
}

function New-WorkerSettings {
  return New-ScheduledTaskSettingsSet `
    -AllowStartIfOnBatteries `
    -DontStopIfGoingOnBatteries `
    -StartWhenAvailable `
    -MultipleInstances IgnoreNew `
    -ExecutionTimeLimit $limit
}

function Get-Shape($trig, $set) {
  $lim = [string]$set.ExecutionTimeLimit
  if (-not $lim -or $lim -eq "P0D") { $lim = "PT0S" }
  [ordered]@{
    executionTimeLimit = $lim
    repetitionInterval = [string]$trig.Repetition.Interval
    repetitionDuration = [string]$trig.Repetition.Duration
  }
}

if ($PrintOnly) {
  Get-Shape (New-WorkerTrigger) (New-WorkerSettings) | ConvertTo-Json -Compress
  exit 0
}

if ($CleanupOnly) {
  $n = Move-PlaintextRunners
  Write-Host "Moved $n plaintext runner file(s)"
  exit 0
}

if (-not $WorkerScript -or -not $RunnerName -or $WorkerArgs.Count -eq 0) {
  Write-Host "FAIL -WorkerScript, -RunnerName and -WorkerArgs are required"
  exit 1
}
$worker = Join-Path $root $WorkerScript
if (-not (Test-Path $worker)) {
  Write-Host "FAIL missing $worker"
  exit 1
}

if ([Environment]::GetEnvironmentVariable("TP_WORKER_PASSWORD", $PlaintextEnvScope)) {
  Write-Host "FAIL a $PlaintextEnvScope-scope TP_WORKER_PASSWORD exists in plain text. Remove it first: [Environment]::SetEnvironmentVariable('TP_WORKER_PASSWORD', `$null, '$PlaintextEnvScope')"
  exit 1
}

$url = Get-TpEnv "TP_URL"
$email = Get-TpEnv "TP_WORKER_EMAIL"
if (-not $url -or -not $email) {
  Write-Host "FAIL TP_URL and TP_WORKER_EMAIL required"
  exit 1
}

if ($PasswordStdin) {
  $password = [Console]::In.ReadLine()
} else {
  $secure = Read-Host -AsSecureString -Prompt "Worker password for $email"
  $bstr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure)
  try { $password = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($bstr) }
  finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($bstr) }
  $secure = $null
}
if (-not $password) {
  Write-Host "FAIL no password given"
  exit 1
}

$node = (Get-Command node -ErrorAction SilentlyContinue).Source
if (-not $node) { $node = "C:\Program Files\nodejs\node.exe" }
if (-not (Test-Path $node)) {
  Write-Host "FAIL node not found"
  exit 1
}

if (-not (Test-Path $localDir)) {
  New-Item -ItemType Directory -Path $localDir -Force | Out-Null
}
[void](Move-PlaintextRunners)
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
Set-Location '$(Esc-Single $root)'
& '$node' '$(Esc-Single $worker)' $argLine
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
$trigger = New-WorkerTrigger
$settings = New-WorkerSettings
$principal = New-ScheduledTaskPrincipal `
  -UserId $env:USERNAME `
  -LogonType Interactive `
  -RunLevel Limited

Register-ScheduledTask -TaskName $TaskName -Action $action -Trigger $trigger `
  -Settings $settings -Principal $principal -Force | Out-Null

$want = Get-Shape $trigger $settings
$task = Get-ScheduledTask -TaskName $TaskName
$got = Get-Shape $task.Triggers[0] $task.Settings
foreach ($k in $want.Keys) {
  if ([string]$want[$k] -ne [string]$got[$k]) {
    Write-Host ("FAIL registered {0} {1}: want '{2}' got '{3}'" -f $TaskName, $k, $want[$k], $got[$k])
    exit 1
  }
}
Write-Host "Registered $TaskName (time limit $($got.executionTimeLimit), repeat duration '$($got.repetitionDuration)'); read back OK"
Get-ScheduledTask -TaskName $TaskName | Format-List TaskName, State
Get-ScheduledTaskInfo -TaskName $TaskName | Format-List LastRunTime, LastTaskResult, NextRunTime