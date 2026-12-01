#requires -Version 5.1
<#
.SYNOPSIS
  Refuse to serve the production instance while a migration is pending. ASCII ONLY.

.DESCRIPTION
  Gap C16's residual: PocketBase applies pending migrations on `serve`, so a
  restart IS the migration event. That is the shape that held production down for
  about two and a half minutes on 2026-08-25 - pipeline/contract.js fails
  closed at boot against a schema its own migration had not created yet, and
  the boot it refused was the only boot that would have run the migration.
  host/tools/migrate-up.mjs fixed the procedure; this fixes the mechanism.

  Both production start paths dot-source this file:
    register-and-start.ps1  - Assert-NoPendingMigrations, BEFORE it kills the
                              listener, so the human never trades a healthy
                              instance for the discovery.
    start-pocketbase.ps1    - Test-PendingMigrations in the launcher loop,
                              BEFORE the serve arguments, so a reboot with
                              copied-but-unapplied migrations never serves.

  It never applies anything. Unattended DDL at whatever hour the box reboots,
  with no backup step and no rollback (C26 - rollback is a pb_data restore),
  is the worse trade.

  Fail closed: a missing node, a missing serve-guard.mjs, an unreadable
  data.db and a pending migration all withhold Ok. The launcher loop retries,
  so applying the migrations is all it takes to come up.

  ASCII ONLY, same reason as pb-local.ps1: Windows PowerShell 5.1 reads a
  BOM-less dot-sourced file as ANSI.

  It writes nothing to any database - the guard opens data.db read-only.
#>

<#
.SYNOPSIS
  Where serve-guard.mjs lives, for both layouts.
.DESCRIPTION
  On the house server the launcher, secrets.ps1 and the guard all sit in
  the production pb directory; in this repo they sit in host\tools. $PSScriptRoot
  covers both, because this file travels beside the guard in either one.
#>
$script:ServeGuardHome = $PSScriptRoot

function Get-ServeGuardScript {
  # Captured at dot-source time, not read at call time: $PSScriptRoot reverts to
  # the CALLER's script root once the dot-source returns, and the launcher and
  # the guard are not guaranteed to be the same directory in every layout.
  return (Join-Path $script:ServeGuardHome "serve-guard.mjs")
}

<#
.SYNOPSIS
  Ask the guard whether it is safe to serve.
.OUTPUTS
  Hashtable: Ok (bool), Text (string the operator can act on).
#>
function Test-PendingMigrations {
  param(
    [Parameter(Mandatory = $true)][string]$DataDir,
    [Parameter(Mandatory = $true)][string]$MigrationsDir,
    [string]$GuardScript
  )

  if (-not $GuardScript) { $GuardScript = Get-ServeGuardScript }
  if (-not (Test-Path $GuardScript)) {
    # A half-copied deploy that lost serve-guard.mjs must not read as
    # "nothing pending" - that is the mechanism this guard exists to remove.
    return @{ Ok = $false; Text = "REFUSE serve-guard: missing serve-guard.mjs at $GuardScript" }
  }

  # Resolve node ourselves. The call below runs under Continue, and under
  # Continue an unresolvable command name writes an error record instead of
  # throwing - which would leave $LASTEXITCODE holding some earlier command's
  # 0 and hand back Ok on a box with no node at all.
  $nodeCmd = Get-Command node -CommandType Application -ErrorAction SilentlyContinue |
    Select-Object -First 1
  if (-not $nodeCmd) {
    return @{ Ok = $false; Text = "REFUSE serve-guard: node is not on PATH" }
  }

  # $ErrorActionPreference is NOT this guard's to inherit, and both production
  # start scripts set it to Stop at the top of the file. Windows PowerShell 5.1
  # turns every stderr line of a native command under `2>&1` into an
  # ErrorRecord, and under Stop that ErrorRecord is a TERMINATING error.
  # node:sqlite prints "ExperimentalWarning: SQLite is an experimental feature"
  # to stderr on EVERY run, so under Stop this threw before it ever saw an exit
  # code, the catch below classified it as "could not run node", and the guard
  # refused every start - including the ones it exists to permit. A guard whose
  # answer depends on the caller's preference variable is not a guard.
  $out = ""
  $err = ""
  $code = 0
  $prevEap = $ErrorActionPreference
  $ErrorActionPreference = "Continue"
  try {
    $lines = & $nodeCmd.Path $GuardScript --data $DataDir --migrations $MigrationsDir 2>&1
    $code = $LASTEXITCODE
    $out = (($lines |
      Where-Object { $_ -isnot [System.Management.Automation.ErrorRecord] }) | Out-String).Trim()
    $err = (($lines |
      Where-Object { $_ -is [System.Management.Automation.ErrorRecord] } |
      ForEach-Object { $_.ToString() }) | Out-String).Trim()
  } catch {
    return @{ Ok = $false; Text = ("REFUSE serve-guard: could not run node " + $GuardScript + ": " + $_.Exception.Message) }
  } finally {
    $ErrorActionPreference = $prevEap
  }
  if ($code -ne 0) {
    # stdout carries every refusal the guard classified itself. stderr is the
    # fallback for the ones it could not - a node stack trace is the only thing
    # the operator has to act on there, so it must not be dropped.
    if (-not $out) { $out = $err }
    if (-not $out) { $out = "REFUSE serve-guard: node exited $code with no output" }
    return @{ Ok = $false; Text = $out }
  }
  return @{ Ok = $true; Text = $out }
}

<#
.SYNOPSIS
  Throw unless every migration on disk has been applied.
.DESCRIPTION
  For the human entrypoint, which has a console and should stop before it
  touches a running instance.
#>
function Assert-NoPendingMigrations {
  param(
    [Parameter(Mandatory = $true)][string]$DataDir,
    [Parameter(Mandatory = $true)][string]$MigrationsDir,
    [string]$GuardScript
  )

  $r = Test-PendingMigrations -DataDir $DataDir -MigrationsDir $MigrationsDir -GuardScript $GuardScript
  if (-not $r.Ok) { throw $r.Text }
  Write-Host $r.Text
}
