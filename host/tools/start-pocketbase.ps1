# start-pocketbase.ps1 - task body for TripPlannerPocketBase (not a human entrypoint).
# Use register-and-start.ps1 to register the task and start it.
#
# TripPlanner port, Tailscale bind only. Superuser must exist before first serve.
# Health Tracker owns its own port - do not touch it.
# ASCII only for Windows PowerShell 5.1.

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
$port = [int]$topo.tripplanner_port
$bind = "$($topo.tailscale_ip):${port}"
$root = Get-TripPlannerPbDir $topo
$exe  = Join-TripPlannerPath $root "pocketbase.exe"
$log  = Join-TripPlannerPath $root "pb-launcher.log"

function Write-Log([string]$m) {
  ("{0} {1}" -f (Get-Date -Format o), $m) | Out-File -FilePath $log -Append -Encoding utf8
}

# Gap C16's residual: `serve` applies pending migrations, so a start is the
# migration event unless something stops it. The guard travels beside this file
# in both layouts (pb\ on the house server, host\tools\ in the repo).
#
# Dot-sourced HERE, below Write-Log and behind a retry, not at the top of the
# file: a deploy that copied the start scripts and forgot pb-serve-guard.ps1
# would otherwise throw before the first log line, and the scheduled task would
# exit leaving pb-launcher.log with nothing in it - down, silently, with nothing
# retrying. A pending migration already comes up on its own once migrate-up.mjs
# runs; the guard's own absence gets the same treatment, and says so in the log.
$serveGuard = Join-Path $PSScriptRoot "pb-serve-guard.ps1"
while (-not (Test-Path $serveGuard)) {
  Write-Log ("NOT SERVING: missing " + $serveGuard +
    " - it must be deployed beside start-pocketbase.ps1 (gap C16)")
  Start-Sleep -Seconds 30
}
. $serveGuard

function ListenerPid {
  $c = Get-NetTCPConnection -LocalPort $port -State Listen -ErrorAction SilentlyContinue |
    Select-Object -First 1
  if ($c) { return [int]$c.OwningProcess }
  return 0
}

function IsPocketBaseProcess([int]$procId) {
  if ($procId -le 0) { return $false }
  try {
    $p = Get-Process -Id $procId -ErrorAction Stop
    $name = ($p.ProcessName + " " + $p.Path)
    return ($name -match "pocketbase")
  } catch {
    return $false
  }
}

Write-Log "=== TripPlanner launcher started ==="
while ($true) {
  $pidListen = ListenerPid
  if ($pidListen -gt 0) {
    if (-not (IsPocketBaseProcess $pidListen)) {
      Write-Log ("WARN port $port listening by non-pocketbase pid=$pidListen; sleeping")
    }
    try {
      $null = Invoke-WebRequest -Uri "http://$bind/api/health" -UseBasicParsing -TimeoutSec 3
    } catch {
      Write-Log ("WARN port $port listening (pid=$pidListen) but health failed: " + $_.Exception.Message)
    }
    Start-Sleep -Seconds 30
    continue
  }

  $waited = 0
  while (-not (Test-Path $exe)) {
    if ($waited -eq 0) { Write-Log "waiting for $exe" }
    Start-Sleep -Seconds 5
    $waited += 5
    if ($waited -ge 600) {
      Write-Log "exe still missing after $waited s; still waiting"
      $waited = 0
    }
  }

  # BEFORE the serve arguments, never after. A pending migration here means the
  # files were copied and migrate-up.mjs was not run; serving would apply the
  # DDL unattended and boot the hooks against a schema that is still changing.
  # The loop retries, so running migrate-up.mjs is all it takes to come up -
  # no second operator step, no scheduled task to restart by hand.
  $guard = Test-PendingMigrations -DataDir "$root\pb_data" -MigrationsDir "$root\pb_migrations"
  if (-not $guard.Ok) {
    Write-Log ("NOT SERVING: " + $guard.Text)
    Start-Sleep -Seconds 30
    continue
  }
  Write-Log $guard.Text

  Write-Log "starting PocketBase on $bind (Tailscale only)"
  $a = @(
    "serve"
    "--http=$bind"
    "--dir=$root\pb_data"
    "--migrationsDir=$root\pb_migrations"
    "--hooksDir=$root\pb_hooks"
  )
  $p = Start-Process -FilePath $exe -ArgumentList $a -WorkingDirectory $root -NoNewWindow -PassThru
  $p.WaitForExit()
  Write-Log "PocketBase exited (code=$($p.ExitCode)); restarting in 5s"
  Start-Sleep -Seconds 5
}
