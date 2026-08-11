# start-pocketbase.ps1 — TripPlanner PocketBase launcher for SERVER-2019.
#
# Port 8091, Tailscale bind only. Superuser must exist before first serve
# (see tools/install-server.ps1). Never open the installer browser.
#
# Health Tracker owns 8090 — do not touch it.

$ErrorActionPreference = "Stop"
$port = 8091
$bind = "100.102.12.105:${port}"
$root = "Z:\Dad\Coding\TripPlanner\pb"
$exe  = Join-Path $root "pocketbase.exe"
$log  = Join-Path $root "pb-launcher.log"

function Write-Log([string]$m) {
  ("{0} {1}" -f (Get-Date -Format o), $m) | Out-File -FilePath $log -Append -Encoding utf8
}

Write-Log "=== TripPlanner launcher started ==="
while ($true) {
  if (Get-NetTCPConnection -LocalPort $port -State Listen -ErrorAction SilentlyContinue) {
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
