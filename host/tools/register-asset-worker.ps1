# Register a dad2023 asset worker as a Windows scheduled task.
# One pass per minute, or with -AtLogon one long-lived run. TP_URL from env.
# The worker account defaults to asset-worker@tripplanner.local. ASCII only.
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
# Registers a scheduled task on THIS machine. It never opens the production listener.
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
# Nobody types it, and it is never read from the environment or from stdin.
# The script reuses the DPAPI file for this task when the stored account
# matches. Otherwise it makes a random password and has
# provision-asset-worker.ps1 set it on the PocketBase host. The request goes
# on a hidden child process's stdin, never on a command line. The default
# child is ssh -o BatchMode=yes to server2019. Tests pass -ProvisionCommand.
# -Rotate, an unreadable file, or a different -WorkerEmail mints a new one.
# A failed provision stores nothing. The script refuses to run while a
# User-scope TP_WORKER_PASSWORD exists (HKCU\Environment is plain text);
# remove it first with
#   [Environment]::SetEnvironmentVariable('TP_WORKER_PASSWORD', $null, 'User')
#
# OLD PLAINTEXT RUNNERS
# ---------------------
# Runners written before DPAPI held the password in clear text. Once the new
# DPAPI password file is written, every run moves any file in the runner
# folder that still assigns TP_WORKER_PASSWORD a literal into
# <Root>\_work\worker-runner-backup\<stamp>\ and DPAPI-encrypts it there
# (CurrentUser scope, saved as <name>.dpapi, base64). Any file already in the
# backup folder that is not a .dpapi file (backups from before this change)
# is encrypted the same way. Nothing plaintext is left in the runner folder
# or the backup folder, and the old files stay recoverable by this account:
#   [Text.Encoding]::UTF8.GetString([Security.Cryptography.ProtectedData]::Unprotect(
#     [Convert]::FromBase64String((Get-Content X.dpapi -Raw).Trim()), $null, 'CurrentUser'))
# -BackupDir must be inside <Root>\_work (gitignored); anything else is refused.
# -CleanupOnly does only the move and encrypt.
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
  # Start once at logon and stay running (the event-driven asset watcher)
  # instead of repeating every minute. Restarts on failure; never repeats.
  [switch]$AtLogon,
  # The checkout the task runs from. Defaults to the checkout this script is
  # in. Tests pass a temp folder so they never touch the live checkout.
  [string]$Root = "",
  # Where the runner and its password file go. Tests pass a temp folder so
  # they never overwrite the real runner.
  [string]$LocalDir = "",
  # Where old plaintext runners are moved. Defaults to <Root>\_work\worker-runner-backup.
  [string]$BackupDir = "",
  # Account to provision. Overrides TP_WORKER_EMAIL. Default is the asset worker.
  [string]$WorkerEmail = "",
  # Mint a new password even when a stored credential for this account exists.
  [switch]$Rotate,
  # PocketBase host the hidden provisioner ssh's to.
  [string]$ProvisionHost = "server2019",
  # Replacement for the default ssh provisioner. Tests pass a fake.
  [string[]]$ProvisionCommand = @(),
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
. (Join-Path $PSScriptRoot "ops-common.ps1")
. (Join-Path $PSScriptRoot "worker-files.ps1")
. (Join-Path $PSScriptRoot "worker-task.ps1")
. (Join-Path $PSScriptRoot "worker-provision.ps1")
$WorkerToolsDir = $PSScriptRoot
if (-not $Root) { $Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot) }
if (-not [System.IO.Path]::IsPathRooted($Root)) {
  Write-Host "FAIL -Root must be an absolute path"
  exit 1
}
$root = [System.IO.Path]::GetFullPath($Root).TrimEnd('\')
$localDir = $LocalDir
if (-not $localDir) { $localDir = Join-Path $env:LOCALAPPDATA "TripPlanner" }
$workDir = Join-Path $root "_work"
$backupDir = $BackupDir
if (-not $backupDir) { $backupDir = Join-Path $workDir "worker-runner-backup" }
if (-not [System.IO.Path]::IsPathRooted($backupDir)) {
  Write-Host "FAIL -BackupDir must be an absolute path inside $workDir"
  exit 1
}
$backupDir = [System.IO.Path]::GetFullPath($backupDir).TrimEnd('\')
if (-not $backupDir.StartsWith($workDir + "\", [System.StringComparison]::OrdinalIgnoreCase)) {
  Write-Host "FAIL -BackupDir must be inside $workDir (gitignored), got $backupDir"
  exit 1
}

function Get-TpEnv([string]$name) {
  $val = [Environment]::GetEnvironmentVariable($name, "Process")
  if (-not $val) {
    $val = [Environment]::GetEnvironmentVariable($name, "User")
  }
  return $val
}

$limit = To-Span $ExecutionTimeLimit "-ExecutionTimeLimit"

if ($PrintOnly) {
  $shape = Get-Shape (New-WorkerTrigger) (New-WorkerSettings)
  $act = New-WorkerAction (Join-Path $localDir $RunnerName)
  $shape.execute = [string]$act.Execute
  $shape.arguments = [string]$act.Arguments
  $shape | ConvertTo-Json -Compress
  exit 0
}

if ($CleanupOnly) {
  $n = Protect-PlaintextRunners
  Write-Host "Moved or encrypted $n plaintext runner file(s)"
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
if (-not $url) {
  Write-Host "FAIL TP_URL required"
  exit 1
}
$email = $WorkerEmail
if (-not $email) { $email = Get-TpEnv "TP_WORKER_EMAIL" }
if (-not $email) { $email = "asset-worker@tripplanner.local" }

$node = (Get-Command node -ErrorAction SilentlyContinue).Source
if (-not $node) { $node = "C:\Program Files\nodejs\node.exe" }
if (-not (Test-Path $node)) {
  Write-Host "FAIL node not found"
  exit 1
}

if (-not (Test-Path $localDir)) {
  New-Item -ItemType Directory -Path $localDir -Force | Out-Null
}
$runner = Join-Path $localDir $RunnerName
$credFile = Join-Path $localDir ($TaskName + ".password.dpapi")
$emailFile = Join-Path $localDir ($TaskName + ".email")


$storedEmail = ""
if (Test-Path -LiteralPath $emailFile) {
  $storedEmail = [System.IO.File]::ReadAllText($emailFile).Trim()
}
$storedPw = Read-DpapiText $credFile
$reuse = (-not $Rotate) -and $storedPw -and ($storedEmail -eq $email)
if ($reuse) {
  Write-Host "Reusing the stored worker credential for $email"
} else {
  $password = New-WorkerPassword
  $prov = Invoke-WorkerProvision $email $password $url
  if (-not $prov.ok) {
    Write-Host "FAIL could not provision the worker account $($prov.detail); nothing stored"
    exit 1
  }
  # The password never goes into the runner. DPAPI, CurrentUser scope, so only
  # this Windows user on this machine can read it back. .NET directly, so a
  # pwsh-polluted PSModulePath cannot break it.
  $blob = Protect-TripPlannerBytes ([System.Text.Encoding]::UTF8.GetBytes($password))
  [System.IO.File]::WriteAllText($credFile, [Convert]::ToBase64String($blob), (New-Object System.Text.UTF8Encoding $false))
  [System.IO.File]::WriteAllText($emailFile, $email, (New-Object System.Text.UTF8Encoding $false))
  $password = $null
  Write-Host "$email $($prov.action)"
}
# Only now that the new encrypted password file exists are the old plaintext
# runners moved and encrypted.
[void](Protect-PlaintextRunners)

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

$action = New-WorkerAction $runner
$trigger = New-WorkerTrigger
$settings = New-WorkerSettings
$principal = New-ScheduledTaskPrincipal `
  -UserId $env:USERNAME `
  -LogonType Interactive `
  -RunLevel Limited

Register-TripPlannerTask -TaskName $TaskName -Action $action -Trigger $trigger `
  -Settings $settings -Principal $principal

$want = Get-Shape $trigger $settings
$task = Get-ScheduledTask -TaskName $TaskName
$got = Get-Shape $task.Triggers[0] $task.Settings
foreach ($k in $want.Keys) {
  if ([string]$want[$k] -ne [string]$got[$k]) {
    Write-Host ("FAIL registered {0} {1}: want '{2}' got '{3}'" -f $TaskName, $k, $want[$k], $got[$k])
    exit 1
  }
}
if (@($task.Actions).Count -ne 1) {
  Write-Host ("FAIL registered {0} has {1} actions, want 1" -f $TaskName, @($task.Actions).Count)
  exit 1
}
$wantRun = Get-RunShape $action $principal
$gotRun = Get-RunShape $task.Actions[0] $task.Principal
# Task Scheduler may report the account as DOMAIN\user or user.
$gotRun.userId = ($gotRun.userId -split '\\')[-1]
$wantRun.userId = ($wantRun.userId -split '\\')[-1]
foreach ($k in $wantRun.Keys) {
  if (-not [string]::Equals([string]$wantRun[$k], [string]$gotRun[$k], [System.StringComparison]::OrdinalIgnoreCase)) {
    Write-Host ("FAIL registered {0} {1}: want '{2}' got '{3}'" -f $TaskName, $k, $wantRun[$k], $gotRun[$k])
    exit 1
  }
}
Write-Host "Registered $TaskName (time limit $($got.executionTimeLimit), repeat duration '$($got.repetitionDuration)'); read back OK"
Get-ScheduledTask -TaskName $TaskName | Format-List TaskName, State
Get-ScheduledTaskInfo -TaskName $TaskName | Format-List LastRunTime, LastTaskResult, NextRunTime
