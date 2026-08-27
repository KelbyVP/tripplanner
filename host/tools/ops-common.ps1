# Shared prologue for the SERVER-2019 ops scripts. ASCII only.
# Dot-source it, then call Connect-TripPlannerOps.
#
# Every ops script opened the same way: the same four paths, the same
# secrets.ps1 dot-source, the same two health probes, the same superuser
# auth-with-password, the same Authorization header. Held once per script,
# a change to the base URL or to the health probe reached only the script
# someone happened to be editing. It lives here now.
#
# Read-only by itself: it probes health and authenticates. It writes nothing.

function Connect-TripPlannerOps {
  param(
    [string]$Root = "Z:\Dad\Coding\TripPlanner",
    [string]$Base = "http://100.102.12.105:8091",
    # Health Tracker on 8090 is a different app. Probed, never touched.
    [string]$PeerHealthUrl = "http://127.0.0.1:8090/api/health"
  )

  $pbRoot = Join-Path $Root "host"
  $tools = Join-Path $Root "tools"

  . (Join-Path $tools "secrets.ps1")
  $creds = Get-TripPlannerAdminCreds -Root $pbRoot

  Write-Host "=== health ==="
  $tp = Invoke-RestMethod -Uri "$Base/api/health"
  Write-Host ("tripplanner " + ($tp | ConvertTo-Json -Compress))
  try {
    $ht = Invoke-RestMethod -Uri $PeerHealthUrl
    Write-Host ("health_tracker " + ($ht | ConvertTo-Json -Compress))
  } catch {
    Write-Host ("health_tracker WARN: " + $_.Exception.Message)
  }

  $body = @{ identity = $creds.Email; password = $creds.Password } | ConvertTo-Json
  $auth = Invoke-RestMethod -Uri "$Base/api/collections/_superusers/auth-with-password" `
    -Method POST -Body $body -ContentType "application/json"

  return @{
    Root = $Root
    PbRoot = $pbRoot
    Tools = $tools
    Base = $Base
    Creds = $creds
    Headers = @{ Authorization = $auth.token }
  }
}
