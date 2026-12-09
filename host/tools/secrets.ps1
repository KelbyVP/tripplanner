# Shared admin credential load for TripPlanner ops scripts.
# ASCII only (Windows PowerShell 5.1). Dot-source from register-and-start / check.
#
# Order: env TP_ADMIN_EMAIL + TP_ADMIN_PASSWORD, else pb-superuser.secrets.json
# next to the calling script (or under the production pb directory).

function Get-TripPlannerAdminCreds {
  param(
    [string]$Root = ""
  )

  $email = $env:TP_ADMIN_EMAIL
  $password = $env:TP_ADMIN_PASSWORD
  if ($email -and $password) {
    return @{ Email = $email; Password = $password }
  }

  if (-not (Get-Command Get-TripPlannerTopology -ErrorAction SilentlyContinue)) {
    . (Join-Path $PSScriptRoot "ops-common.ps1")
  }
  $topo = Get-TripPlannerTopology
  $candidates = @()
  if ($Root) { $candidates += (Join-Path $Root "pb-superuser.secrets.json") }
  if ($PSScriptRoot) {
    $candidates += (Join-Path $PSScriptRoot "pb-superuser.secrets.json")
  }
  $candidates += (Join-TripPlannerPath (Get-TripPlannerPbDir $topo) "pb-superuser.secrets.json")

  foreach ($path in $candidates) {
    if ($path -and (Test-Path $path)) {
      $sec = Get-Content $path -Raw | ConvertFrom-Json
      $secretPw = ""
      if ($sec.PSObject.Properties["password_dpapi"] -and $sec.password_dpapi) {
        $secretPw = Unprotect-TripPlannerText ([string]$sec.password_dpapi)
      } elseif ($sec.PSObject.Properties["password"] -and $sec.password) {
        $secretPw = [string]$sec.password
      }
      if (-not $sec.email -or -not $secretPw) {
        throw "secrets file $path missing email or password"
      }
      return @{ Email = [string]$sec.email; Password = $secretPw }
    }
  }

  throw "Set TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD, or create pb-superuser.secrets.json"
}
