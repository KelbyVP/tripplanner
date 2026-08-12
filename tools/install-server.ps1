# Deprecated entrypoint. Use register-and-start.ps1.
# Kept so older docs and muscle memory still work.
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$target = Join-Path $here "register-and-start.ps1"
if (-not (Test-Path $target)) {
  $target = "Z:\Dad\Coding\TripPlanner\pb\register-and-start.ps1"
}
Write-Host "install-server.ps1 redirects to register-and-start.ps1"
& $target
exit $LASTEXITCODE
