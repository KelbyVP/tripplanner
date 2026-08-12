# Restart TripPlannerPocketBase so new hooks/migrations load.
# ASCII only.
$ErrorActionPreference = "Stop"
Stop-ScheduledTask -TaskName TripPlannerPocketBase -ErrorAction SilentlyContinue
Get-NetTCPConnection -LocalPort 8091 -State Listen -ErrorAction SilentlyContinue |
  ForEach-Object { Stop-Process -Id $_.OwningProcess -Force -ErrorAction SilentlyContinue }
Start-Sleep -Seconds 2
Start-ScheduledTask -TaskName TripPlannerPocketBase
Start-Sleep -Seconds 5
& (Join-Path $PSScriptRoot "check-foundation.ps1")
