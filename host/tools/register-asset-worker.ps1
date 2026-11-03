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

function Esc-Single([string]$s) {
  if ($null -eq $s) { return "" }
  return ($s -replace "'", "''")
}

function Protect-FileInPlace([string]$src, [string]$dest) {
  # DPAPI-encrypt $src into $dest (base64), read it back, then delete $src.
  Add-Type -AssemblyName System.Security
  $bytes = [System.IO.File]::ReadAllBytes($src)
  $blob = [System.Security.Cryptography.ProtectedData]::Protect($bytes, $null,
    [System.Security.Cryptography.DataProtectionScope]::CurrentUser)
  [System.IO.File]::WriteAllText($dest, [Convert]::ToBase64String($blob), (New-Object System.Text.UTF8Encoding $false))
  $check = [System.Security.Cryptography.ProtectedData]::Unprotect(
    [Convert]::FromBase64String([System.IO.File]::ReadAllText($dest).Trim()), $null,
    [System.Security.Cryptography.DataProtectionScope]::CurrentUser)
  if ([Convert]::ToBase64String($check) -cne [Convert]::ToBase64String($bytes)) {
    throw "encrypted copy of $src does not read back; plaintext left in place"
  }
  Remove-Item -LiteralPath $src -Force
}

function Protect-PlaintextRunners {
  # Move plaintext runners out of the runner folder into a new backup stamp,
  # encrypted, then encrypt any plaintext file already in the backup folder.
  $n = 0
  if (Test-Path -LiteralPath $localDir) {
    $hits = @(Get-ChildItem -LiteralPath $localDir -File -Force | Where-Object {
        $_.Length -lt 1MB -and (Select-String -LiteralPath $_.FullName -Pattern "TP_WORKER_PASSWORD\s*=\s*['""]" -Quiet)
      })
    if ($hits.Count -gt 0) {
      $dest = Join-Path $backupDir (Get-Date -Format "yyyyMMdd-HHmmss")
      New-Item -ItemType Directory -Path $dest -Force | Out-Null
      foreach ($h in $hits) {
        Protect-FileInPlace $h.FullName (Join-Path $dest ($h.Name + ".dpapi"))
        Write-Host ("Moved plaintext runner {0} to {1} (DPAPI-encrypted)" -f $h.Name, $dest)
        $n++
      }
    }
  }
  if (Test-Path -LiteralPath $backupDir) {
    $old = @(Get-ChildItem -LiteralPath $backupDir -File -Recurse -Force | Where-Object { $_.Extension -ine ".dpapi" })
    foreach ($o in $old) {
      Protect-FileInPlace $o.FullName ($o.FullName + ".dpapi")
      Write-Host ("Encrypted backup {0}" -f $o.FullName)
      $n++
    }
  }
  return $n
}

function To-Span([string]$iso, [string]$what) {
  try { return [System.Xml.XmlConvert]::ToTimeSpan($iso) } catch {
    Write-Host "FAIL $what must be an ISO 8601 duration such as PT0S, got $iso"
    exit 1
  }
}
$limit = To-Span $ExecutionTimeLimit "-ExecutionTimeLimit"

function New-WorkerTrigger {
  if ($AtLogon) { return New-ScheduledTaskTrigger -AtLogOn -User $env:USERNAME }
  if ($RepetitionDuration) {
    return New-ScheduledTaskTrigger -Once -At (Get-Date) `
      -RepetitionInterval (New-TimeSpan -Minutes 1) `
      -RepetitionDuration (To-Span $RepetitionDuration "-RepetitionDuration")
  }
  # No -RepetitionDuration: repeat indefinitely.
  return New-ScheduledTaskTrigger -Once -At (Get-Date) -RepetitionInterval (New-TimeSpan -Minutes 1)
}

function New-WorkerSettings {
  if ($AtLogon) {
    return New-ScheduledTaskSettingsSet `
      -AllowStartIfOnBatteries `
      -DontStopIfGoingOnBatteries `
      -StartWhenAvailable `
      -MultipleInstances IgnoreNew `
      -RestartCount 999 `
      -RestartInterval (New-TimeSpan -Minutes 1) `
      -ExecutionTimeLimit $limit
  }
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
  $kind = "once"
  if ([string]$trig.CimClass.CimClassName -match "Logon") { $kind = "logon" }
  [ordered]@{
    triggerKind        = $kind
    executionTimeLimit = $lim
    repetitionInterval = [string]$trig.Repetition.Interval
    repetitionDuration = [string]$trig.Repetition.Duration
  }
}

# conhost --headless gives powershell no console window at all, so a task
# that runs while the user is logged on never flashes or holds a window.
function New-WorkerAction([string]$runnerPath) {
  return New-ScheduledTaskAction `
    -Execute (Join-Path $env:SystemRoot "System32\conhost.exe") `
    -Argument "--headless powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$runnerPath`"" `
    -WorkingDirectory $root
}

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
Add-Type -AssemblyName System.Security
$credFile = Join-Path $localDir ($TaskName + ".password.dpapi")
$emailFile = Join-Path $localDir ($TaskName + ".email")

function New-WorkerPassword {
  $bytes = New-Object byte[] 32
  $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
  try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
  return ([Convert]::ToBase64String($bytes).TrimEnd("=").Replace("+", "-").Replace("/", "_"))
}

function Read-DpapiText([string]$path) {
  if (-not (Test-Path -LiteralPath $path)) { return $null }
  try {
    $raw = [System.IO.File]::ReadAllText($path).Trim()
    $blob = [Convert]::FromBase64String($raw)
    $plain = [System.Security.Cryptography.ProtectedData]::Unprotect(
      $blob, $null, [System.Security.Cryptography.DataProtectionScope]::CurrentUser)
    return [System.Text.Encoding]::UTF8.GetString($plain)
  } catch { return $null }
}

function Format-ProcArgs([string[]]$items) {
  $out = @()
  foreach ($a in $items) {
    if ($a -match '\s') { $out += ('"' + ($a -replace '"', '\"') + '"') }
    else { $out += $a }
  }
  return ($out -join " ")
}

function Get-ProvisionBootstrap {
  # Runs on the PocketBase host. Line 1 is the provision script, base64.
  # Line 2 is the JSON request. Both arrive on stdin; neither is on argv.
  $text = @'
$ErrorActionPreference = "Stop"
$scriptLine = [Console]::In.ReadLine()
$request = [Console]::In.ReadLine()
$dir = Join-Path $env:TEMP ("tp-prov-" + [guid]::NewGuid().ToString("n"))
New-Item -ItemType Directory -Path $dir | Out-Null
$file = Join-Path $dir "provision-asset-worker.ps1"
[System.IO.File]::WriteAllText($file, [System.Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($scriptLine)), (New-Object System.Text.UTF8Encoding $false))
$inner = New-Object System.Diagnostics.ProcessStartInfo
$inner.FileName = "powershell.exe"
$inner.Arguments = "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File `"$file`""
$inner.UseShellExecute = $false
$inner.CreateNoWindow = $true
$inner.RedirectStandardInput = $true
$inner.RedirectStandardOutput = $true
$inner.RedirectStandardError = $true
$child = [System.Diagnostics.Process]::Start($inner)
$child.StandardInput.WriteLine($request)
$child.StandardInput.Close()
$cout = $child.StandardOutput.ReadToEnd()
$cerr = $child.StandardError.ReadToEnd()
$child.WaitForExit()
Remove-Item -LiteralPath $dir -Recurse -Force
if ($cout) { [Console]::Out.Write($cout) }
if ($cerr) { [Console]::Error.Write($cerr) }
exit $child.ExitCode
'@
  return [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($text))
}

function Invoke-WorkerProvision([string]$account, [string]$secret, [string]$pbUrl) {
  $provPath = Join-Path $PSScriptRoot "provision-asset-worker.ps1"
  # Raw bytes, not ReadAllText: a default encoding would change the payload
  # the other side hashes against the file.
  $scriptB64 = [Convert]::ToBase64String([System.IO.File]::ReadAllBytes($provPath))
  if (-not $pbUrl) { return @{ ok = $false; detail = "TP_URL required" } }
  $request = (@{ email = $account; password = $secret; url = $pbUrl } | ConvertTo-Json -Compress)
  $cmd = @($ProvisionCommand)
  if ($cmd.Count -eq 0) {
    $cmd = @("ssh", "-o", "BatchMode=yes", $ProvisionHost, "powershell", "-NoProfile", "-NonInteractive", "-EncodedCommand", "{BOOTSTRAP}")
    $cmd[$cmd.Count - 1] = Get-ProvisionBootstrap
  }
  $psi = New-Object System.Diagnostics.ProcessStartInfo
  $psi.FileName = $cmd[0]
  $tail = @()
  for ($i = 1; $i -lt $cmd.Count; $i++) { $tail += $cmd[$i] }
  $psi.Arguments = (Format-ProcArgs $tail)
  $psi.CreateNoWindow = $true
  $psi.UseShellExecute = $false
  $psi.RedirectStandardInput = $true
  $psi.RedirectStandardOutput = $true
  $psi.RedirectStandardError = $true
  $p = [System.Diagnostics.Process]::Start($psi)
  # The default StreamWriter follows the console code page. Write the two
  # lines as UTF-8 with no BOM so the other side reads the base64 unchanged.
  $stdin = New-Object System.IO.StreamWriter($p.StandardInput.BaseStream, (New-Object System.Text.UTF8Encoding $false))
  $stdin.WriteLine($scriptB64)
  $stdin.WriteLine($request)
  $stdin.Flush()
  $stdin.Close()
  $out = $p.StandardOutput.ReadToEnd()
  $errText = $p.StandardError.ReadToEnd()
  $p.WaitForExit()
  $detail = (($out + " " + $errText) -replace '\s+', ' ').Trim()
  $action = ""
  if ($detail -match "PROVISIONED created ") { $action = "created" }
  elseif ($detail -match "PROVISIONED reset ") { $action = "reset" }
  return @{ ok = ($p.ExitCode -eq 0 -and $action); action = $action; detail = $detail }
}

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
  $blob = [System.Security.Cryptography.ProtectedData]::Protect(
    [System.Text.Encoding]::UTF8.GetBytes($password), $null,
    [System.Security.Cryptography.DataProtectionScope]::CurrentUser)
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

Register-ScheduledTask -TaskName $TaskName -Action $action -Trigger $trigger `
  -Settings $settings -Principal $principal -Force | Out-Null

function Get-RunShape($act, $prin) {
  [ordered]@{
    execute          = [string]$act.Execute
    arguments        = [string]$act.Arguments
    workingDirectory = [string]$act.WorkingDirectory
    userId           = [string]$prin.UserId
    logonType        = [string]$prin.LogonType
    runLevel         = [string]$prin.RunLevel
  }
}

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