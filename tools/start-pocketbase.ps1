# start-pocketbase.ps1 - task body for TripPlannerPocketBase (not a human entrypoint).
# Use register-and-start.ps1 to register the task and start it.
#
# Port 8091, Tailscale bind only. Superuser must exist before first serve.
# Health Tracker owns 8090 - do not touch it.
# ASCII only for Windows PowerShell 5.1.

$ErrorActionPreference = "Stop"
$port = 8091
$bind = "100.102.12.105:${port}"
$root = "Z:\Dad\Coding\TripPlanner\pb"
$exe  = Join-Path $root "pocketbase.exe"
$log  = Join-Path $root "pb-launcher.log"

function Write-Log([string]$m) {
  ("{0} {1}" -f (Get-Date -Format o), $m) | Out-File -FilePath $log -Append -Encoding utf8
}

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
