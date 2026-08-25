#requires -Version 5.1
<#
.SYNOPSIS
  Start and stop a LOCAL TripPlanner PocketBase. ASCII ONLY.

.DESCRIPTION
  The one spin-up in this repo. Dot-source it, then call Start-LocalPocketBase.

  It exists because tools/verify.ps1 held the only code that started a
  PocketBase, upserted a superuser before serve (no installer browser), waited
  on /api/health and handed back a base URL - and the gate deletes its data
  directory on the way out. Running a pipeline by hand needs the same block and
  needs the data to survive, and the obvious move was to copy the block into a
  second script. A copy is the defect this branch has been unwinding, and the
  duplication gate cannot see this one: jscpd reads pb/pb_hooks and tools but
  not PowerShell. tests/tools/local_instance.test.js counts the spin-up markers
  across every tools/*.ps1 instead.

  ASCII ONLY, for the same reason tools/verify.ps1 is: Windows PowerShell 5.1
  reads a BOM-less file as ANSI, and the gate dot-sources this file, so one
  UTF-8 dash here breaks the gate.

  Loopback only. The listener is bound to 127.0.0.1 by construction, so nothing
  here can reach or be reached by the production instance.

  It writes nothing to any database: it starts a process and returns a handle.
#>

<#
.SYNOPSIS
  Free a local port by stopping whatever holds it.
.DESCRIPTION
  A previous run that was killed rather than stopped leaves a listener behind,
  and PocketBase would then exit early with a bind error that reads like a
  broken build.
#>
function Clear-LocalPocketBasePort {
  param([Parameter(Mandatory = $true)][int]$Port)

  Get-NetTCPConnection -LocalPort $Port -ErrorAction SilentlyContinue |
    ForEach-Object {
      try { Stop-Process -Id $_.OwningProcess -Force -ErrorAction SilentlyContinue } catch {}
    }
}

<#
.SYNOPSIS
  Start a local PocketBase and wait until it answers /api/health.
.DESCRIPTION
  Throws on every failure path - port still held, exe missing, process exited
  early, never became healthy - so a caller decides how to report it. The gate
  turns the message into its own FAIL line; the local runner prints it; the
  restore rehearsal catches and turns it into a FAIL plus a scratch delete.

  -HealthAttempts and -SkipSuperuser default to what the gate and the local
  runner already did (60 quarter-second polls, superuser upserted), so neither
  passes either. The rehearsal passes both: a restored production copy is
  larger and slower to open, and nothing may write to it.
.OUTPUTS
  Hashtable: Process, BaseUrl, Port, DataDir, AdminEmail, AdminPassword.
#>
function Start-LocalPocketBase {
  param(
    [Parameter(Mandatory = $true)][string]$PbExe,
    [Parameter(Mandatory = $true)][string]$DataDir,
    [Parameter(Mandatory = $true)][string]$MigDir,
    [Parameter(Mandatory = $true)][string]$HookDir,
    [Parameter(Mandatory = $true)][int]$Port,
    [Parameter(Mandatory = $true)][string]$AdminEmail,
    [Parameter(Mandatory = $true)][string]$AdminPassword,
    [Parameter(Mandatory = $true)][string]$LogFile,
    [Parameter(Mandatory = $true)][string]$ErrFile,
    [int]$HealthAttempts = 60,
    [switch]$SkipSuperuser
  )

  if (-not (Test-Path $PbExe)) {
    throw "pocketbase.exe missing at $PbExe - download 0.39.5 into pb\"
  }
  if (-not (Test-Path $MigDir)) { throw "migrations missing at $MigDir" }

  Clear-LocalPocketBasePort -Port $Port

  # Superuser BEFORE serve - prevents the installer browser popup.
  # -SkipSuperuser is for a restored production copy: the A.5 rehearsal asserts
  # that copy is intact, and a write of its own would be asserting a database it
  # had just changed. That failure is silent - _superusers is not one of the 33
  # collections in the content manifest, so counts and hashes still match.
  if (-not $SkipSuperuser) {
    & $PbExe superuser upsert $AdminEmail $AdminPassword --dir $DataDir | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "superuser upsert failed (before serve)" }
  }

  $pbArgs = @(
    "serve",
    "--dir", $DataDir,
    "--hooksDir", $HookDir,
    "--migrationsDir", $MigDir,
    "--http", "127.0.0.1:$Port"
  )

  $pbProc = Start-Process -FilePath $PbExe -ArgumentList $pbArgs `
    -RedirectStandardOutput $LogFile -RedirectStandardError $ErrFile `
    -PassThru -WindowStyle Hidden

  $baseUrl = "http://127.0.0.1:$Port"
  $healthy = $false
  for ($i = 0; $i -lt $HealthAttempts; $i++) {
    Start-Sleep -Milliseconds 250
    if ($pbProc.HasExited) {
      $err = ""
      if (Test-Path $ErrFile) { $err = Get-Content $ErrFile -Raw }
      if (Test-Path $LogFile) { $err += "`n" + (Get-Content $LogFile -Raw) }
      throw "pocketbase exited early (code $($pbProc.ExitCode)): $err"
    }
    try {
      $r = Invoke-WebRequest -Uri "$baseUrl/api/health" -UseBasicParsing -TimeoutSec 2
      if ($r.StatusCode -eq 200) { $healthy = $true; break }
    } catch {}
  }
  if (-not $healthy) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    throw "pocketbase did not become healthy on $baseUrl"
  }

  return @{
    Process = $pbProc
    BaseUrl = $baseUrl
    Port = $Port
    DataDir = $DataDir
    AdminEmail = $AdminEmail
    AdminPassword = $AdminPassword
  }
}

<#
.SYNOPSIS
  Stop an instance returned by Start-LocalPocketBase. Never deletes data.
.DESCRIPTION
  Deleting the data directory is the CALLER's decision and the two callers
  differ on it: the gate is hermetic and throws its scratch dir away, the local
  runner keeps it so generated rows are still there to review.
#>
function Stop-LocalPocketBase {
  param($Instance)

  if ($null -eq $Instance) { return }
  $proc = $Instance.Process
  if ($null -eq $proc) { return }
  try { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue } catch {}
  Start-Sleep -Milliseconds 300
}
