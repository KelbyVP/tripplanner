# Create or reset the asset worker PocketBase account. ASCII only.
# Runs on the PocketBase host. One JSON line on stdin:
#   {"email":"asset-worker@tripplanner.local","password":"...","url":"<TP_URL>"}
# url, when present, wins over -Url. Production listens on the Tailscale
# address, not on loopback, so the registrar sends TP_URL here.
# Superuser login comes from -SecretsFile (pb-superuser.secrets.json).
# Prints one PROVISIONED line. Never prints the password. Never deletes.
param(
  [string]$Url = "",
  [string]$SecretsFile = ""
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
if (-not $Url) { $Url = "http://$($topo.loopback):$($topo.tripplanner_port)" }
$ProgressPreference = "SilentlyContinue"
$base = $Url.TrimEnd("/")

function Fail([string]$msg) {
  Write-Host "FAIL $msg"
  exit 1
}

function Resolve-SecretsFile([string]$given) {
  if ($given) {
    if (Test-Path -LiteralPath $given) { return $given }
    Fail "no superuser secrets file"
  }
  $candidates = @(
    (Join-Path $PSScriptRoot "pb-superuser.secrets.json"),
    (Join-TripPlannerPath (Get-TripPlannerPbDir $topo) "pb-superuser.secrets.json"),
    (Join-Path (Join-Path $topo.repo_root "host") "pb-superuser.secrets.json")
  )
  foreach ($c in $candidates) {
    if ($c -and (Test-Path -LiteralPath $c)) { return $c }
  }
  Fail "no superuser secrets file"
}

function Get-HttpStatus($err) {
  try {
    $resp = $err.Exception.Response
    if ($null -ne $resp -and $null -ne $resp.StatusCode) {
      return [int]$resp.StatusCode
    }
  } catch {}
  $msg = [string]$err.Exception.Message
  if ($msg -match '\((\d{3})\)') { return [int]$Matches[1] }
  return 0
}

function Invoke-Pb([string]$method, [string]$path, $body, [string]$token) {
  $headers = @{ Accept = "application/json" }
  if ($token) { $headers.Authorization = $token }
  $params = @{
    Uri = $base + $path
    Method = $method
    Headers = $headers
    ContentType = "application/json"
  }
  if ($null -ne $body) {
    $params.Body = ($body | ConvertTo-Json -Compress -Depth 6)
  }
  try {
    return Invoke-RestMethod @params
  } catch {
    $code = Get-HttpStatus $_
    Fail "$method $path returned HTTP $code"
  }
}

$secretsPath = Resolve-SecretsFile $SecretsFile
$line = [Console]::In.ReadLine()
if (-not $line) { Fail "empty request" }
try { $req = $line | ConvertFrom-Json } catch { Fail "request is not json" }
$email = [string]$req.email
$password = [string]$req.password
if ($email -notmatch '^[^@\s]+@[^@\s]+\.[^@\s]+$') { Fail "email is not usable" }
if ($password.Length -lt 8) { Fail "password is too short" }
if ($req.url) {
  $given = [string]$req.url
  if ($given -match '://[^/\s]*@' -or $given -notmatch '^https?://[^/\s]+') { Fail "url is not usable" }
  $base = $given.TrimEnd("/")
}

$secrets = Get-Content -Raw -LiteralPath $secretsPath | ConvertFrom-Json
$adminPassword = [string]$secrets.password
if (-not $adminPassword -and $secrets.password_dpapi) {
  try {
    $adminPassword = Unprotect-TripPlannerText ([string]$secrets.password_dpapi)
  } catch {
    Fail "could not decrypt secrets password_dpapi"
  }
}
if (-not $secrets.email -or -not $adminPassword) { Fail "secrets file missing email or password" }
$auth = Invoke-Pb Post "/api/collections/_superusers/auth-with-password" @{
  identity = [string]$secrets.email
  password = $adminPassword
} ""
$token = [string]$auth.token
if (-not $token) { Fail "superuser auth returned no token" }

$filter = [uri]::EscapeDataString('email="' + $email + '"')
$found = Invoke-Pb Get ("/api/collections/users/records?perPage=2&filter=" + $filter) $null $token
$items = @($found.items)
$action = "created"
if ($items.Count -eq 0) {
  $user = Invoke-Pb Post "/api/collections/users/records" @{
    email = $email
    password = $password
    passwordConfirm = $password
    emailVisibility = $true
    verified = $true
    display_name = "Asset worker"
  } $token
  $userId = [string]$user.id
} elseif ($items.Count -eq 1) {
  $action = "reset"
  $userId = [string]$items[0].id
  Invoke-Pb Patch ("/api/collections/users/records/" + $userId) @{
    password = $password
    passwordConfirm = $password
    verified = $true
  } $token | Out-Null
} else {
  Fail "more than one users row for that email"
}

$requestedScopes = @()
$hasScopeRequest = $false
if ($null -ne $req.scope -and ([string]$req.scope).Trim() -ne "") {
  $hasScopeRequest = $true
  $requestedScopes += ([string]$req.scope).Trim()
}
if ($null -ne $req.scopes) {
  $hasScopeRequest = $true
  foreach ($s in @($req.scopes)) {
    $sid = ([string]$s).Trim()
    if ($sid -and ($requestedScopes -notcontains $sid)) { $requestedScopes += $sid }
  }
}
if ($req.auto_scopes -eq $true) {
  $hasScopeRequest = $true
  $allScopes = Invoke-Pb Get "/api/collections/scopes/records?perPage=500" $null $token
  foreach ($sRow in @($allScopes.items)) {
    $sid = ([string]$sRow.id).Trim()
    if ($sid -and ($requestedScopes -notcontains $sid)) { $requestedScopes += $sid }
  }
}

$wfilter = [uri]::EscapeDataString('user="' + $userId + '"')
if (-not $hasScopeRequest) {
  $listed = Invoke-Pb Get ("/api/collections/asset_workers/records?perPage=2&filter=" + $wfilter) $null $token
  if (@($listed.items).Count -eq 0) {
    Invoke-Pb Post "/api/collections/asset_workers/records" @{ user = $userId } $token | Out-Null
  } elseif (@($listed.items).Count -gt 1) {
    Fail "more than one asset_workers row for that user"
  }
} else {
  $listed = Invoke-Pb Get ("/api/collections/asset_workers/records?perPage=500&filter=" + $wfilter) $null $token
  $existingScopes = @()
  $unscopedId = ""
  foreach ($wRow in @($listed.items)) {
    $ws = ([string]$wRow.scope).Trim()
    if ($ws) {
      if ($existingScopes -notcontains $ws) { $existingScopes += $ws }
    } elseif (-not $unscopedId) {
      $unscopedId = [string]$wRow.id
    }
  }
  foreach ($sid in $requestedScopes) {
    if ($existingScopes -contains $sid) { continue }
    if ($unscopedId) {
      Invoke-Pb Patch ("/api/collections/asset_workers/records/" + $unscopedId) @{ scope = $sid } $token | Out-Null
      $unscopedId = ""
    } else {
      Invoke-Pb Post "/api/collections/asset_workers/records" @{ user = $userId; scope = $sid } $token | Out-Null
    }
    $existingScopes += $sid
  }
}

Write-Host "PROVISIONED $action $email"
exit 0
