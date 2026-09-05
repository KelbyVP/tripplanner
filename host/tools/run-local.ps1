#requires -Version 5.1
<#
.SYNOPSIS
  Run a TripPlanner pipeline against a LOCAL PocketBase with the Escape trip
  seeded. ASCII ONLY.

.DESCRIPTION
  The gate is not a dev instance. tools/verify.ps1 starts a PocketBase, runs the
  suite and deletes the data directory on the way out, so nothing survives it -
  which is right for a gate and useless for a pipeline whose whole point is that
  a person reads what a model produced and decides.

  This script is the other caller of host/tools/pb-local.ps1. It brings up an
  instance on its own port, seeds the Escape trip once, exports the four
  environment values every pipeline tool reads, runs one command against it, and
  stops the instance WITHOUT touching the data. Come back tomorrow, run it
  again, and the rows are still there to approve.

  Loopback only. The listener binds 127.0.0.1 and the seed refuses any TP_URL
  that is not loopback: nothing here can reach the production instance.

  ASCII ONLY, because it dot-sources the same file the gate does.

.PARAMETER Command
  One command line, run from the repository root with the environment set.
  Quote it single, so $env:TP_TRIP_ID is expanded here rather than by the shell
  that launched this script.

.PARAMETER KeepRunning
  Hold the instance up until Ctrl+C - for a person who wants to poke at it with
  several commands or a browser.

.PARAMETER Seed
  Re-run the seed even when this data directory has already been seeded. The
  trip bootstrap creates users and would fail on a second pass; the Escape
  timeline upsert is idempotent and safe to repeat.

.EXAMPLE
  # request the nine port walks, then generate them
  host\tools\run-local.ps1 -Command 'node host/tools/walk-request.mjs --trip $env:TP_TRIP_ID'
  host\tools\run-local.ps1 -Command 'node host/tools/walk-worker.mjs --max-walks 9'
  host\tools\run-local.ps1 -Command 'node host/tools/walk-review.mjs --list'
#>
param(
  # Deliberately not the gate's port. tools/verify.ps1 stops whatever holds its
  # port before it serves, so a shared default would kill a local instance
  # mid-run - with the generated rows still uncommitted.
  [int]$Port = 18092,
  [string]$AdminEmail = "admin@tripplanner.test",
  [string]$AdminPassword = "AdminPass-TripPlanner-01!",
  [string]$DataDir = "",
  [string]$Command = "",
  [switch]$KeepRunning,
  [switch]$Seed
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "pb-local.ps1")

# Two levels: this script lives in host\tools\, so the repository root is two
# directories up. One level was right while it lived in tools\ and became
# host\ at the Keel refile, which put every path below a directory too deep.
$Root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$PbExe = Join-Path $Root "host\pocketbase.exe"
$MigDir = Join-Path $Root "host\pb_migrations"
$HookDir = Join-Path $Root "host\pb_hooks"
# Kept, never deleted. _local/ is gitignored; the database in it is the record
# of what a provider answered until a person approves or rejects it.
$LocalRoot = Join-Path $Root "_local"
if (-not $DataDir) { $DataDir = Join-Path $LocalRoot "pb_data" }
$SeedFile = Join-Path $LocalRoot "seed.json"
$LogFile = Join-Path $LocalRoot "pocketbase.log"
$ErrFile = Join-Path $LocalRoot "pocketbase.err"

function Write-Stop([string]$msg) {
  Write-Host "FAIL  $msg"
  exit 1
}

function Ensure-Dir($p) {
  if (-not (Test-Path $p)) { New-Item -ItemType Directory -Path $p -Force | Out-Null }
}

<#
.SYNOPSIS
  Run a node script against the local instance; return its stdout, or stop.
#>
function Invoke-LocalNode {
  param(
    [Parameter(Mandatory = $true)][string[]]$NodeArgs,
    [Parameter(Mandatory = $true)][string]$Label
  )
  $out = Join-Path $LocalRoot ($Label + "-out.txt")
  $err = Join-Path $LocalRoot ($Label + "-err.txt")
  $proc = Start-Process -FilePath "node" -ArgumentList $NodeArgs `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $out -RedirectStandardError $err `
    -PassThru -NoNewWindow -Wait
  $text = ""
  if (Test-Path $out) { $text = Get-Content $out -Raw }
  if ($proc.ExitCode -ne 0) {
    if (Test-Path $err) { $text += "`n" + (Get-Content $err -Raw) }
    Write-Host $text
    Stop-LocalPocketBase -Instance $pbLocal
    Write-Stop "$Label failed (exit $($proc.ExitCode))"
  }
  return $text
}

Ensure-Dir $LocalRoot
Ensure-Dir $DataDir

$pbLocal = $null
try {
  $pbLocal = Start-LocalPocketBase `
    -PbExe $PbExe -DataDir $DataDir -MigDir $MigDir -HookDir $HookDir `
    -Port $Port -AdminEmail $AdminEmail -AdminPassword $AdminPassword `
    -LogFile $LogFile -ErrFile $ErrFile
} catch {
  Write-Stop $_.Exception.Message
}

$exitCode = 0
try {
  $env:TP_URL = $pbLocal.BaseUrl
  $env:TP_ADMIN_EMAIL = $AdminEmail
  $env:TP_ADMIN_PASSWORD = $AdminPassword

  if ($Seed -or -not (Test-Path $SeedFile)) {
    # 1. Users, scopes and the trip - the rows host/tools/seed-escape-timeline.mjs
    #    requires and cannot create.
    if (-not (Test-Path $SeedFile)) {
      $seedText = Invoke-LocalNode -NodeArgs @("host/tools/seed-local-trip.mjs") -Label "seed-local-trip"
      Set-Content -Path $SeedFile -Value $seedText -Encoding UTF8
      Write-Host "seeded the reference Escape trip"
    }
    # 2. The production timeline upsert: 17 days including the nine port calls,
    #    the occasion graph, the thin activities. Idempotent by natural key.
    Invoke-LocalNode -NodeArgs @("host/tools/seed-escape-timeline.mjs") -Label "seed-escape-timeline" | Out-Null
    Write-Host "upserted the Escape timeline"
  }

  # Not $seed: PowerShell variable names are case-insensitive, and [switch]$Seed
  # is a parameter of this script. Assigning an object over a switch is a
  # MetadataError at run time, after the seed has already happened.
  $seedIds = Get-Content $SeedFile -Raw | ConvertFrom-Json
  $env:TP_TRIP_ID = $seedIds.trip
  $env:TP_CREATED_BY = $seedIds.created_by
  # The workers authenticate as a user, not as the superuser: a worker is held
  # to the same scope rules as a person. Without these the instance can request
  # and review but not generate.
  if (-not $seedIds.worker) {
    Write-Stop "seed.json predates the worker credentials - delete $LocalRoot and re-run to re-seed"
  }
  $env:TP_WORKER_EMAIL = $seedIds.worker.email
  $env:TP_WORKER_PASSWORD = $seedIds.worker.password

  Write-Host ("LOCAL  url {0}  trip {1}  created_by {2}  worker {3}  data {4}" -f `
    $env:TP_URL, $env:TP_TRIP_ID, $env:TP_CREATED_BY, $env:TP_WORKER_EMAIL, $DataDir)

  if ($Command) {
    Push-Location $Root
    try {
      Invoke-Expression $Command
      $exitCode = if ($LASTEXITCODE -eq $null) { 0 } else { $LASTEXITCODE }
    } finally {
      Pop-Location
    }
  } elseif ($KeepRunning) {
    Write-Host "instance is up. Ctrl+C to stop it. The data directory is kept either way."
    while ($true) { Start-Sleep -Seconds 5 }
  } else {
    Write-Host "no -Command and no -KeepRunning: nothing to run."
  }
} finally {
  Stop-LocalPocketBase -Instance $pbLocal
  Write-Host ("stopped. data kept at {0} - re-run this script to bring the same rows back up." -f $DataDir)
}

exit $exitCode
