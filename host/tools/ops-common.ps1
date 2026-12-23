# Shared prologue for the house ops scripts. ASCII only.
# Paths, ports and the production host live in topology.json.
# Dot-sourcing this file defines functions only. It does not connect,
# print health, or read a secret.

function Get-TripPlannerTopology {
  $path = Join-Path $PSScriptRoot "topology.json"
  if (-not (Test-Path -LiteralPath $path)) {
    throw "missing topology.json beside ops-common.ps1 ($path)"
  }
  $topo = Get-Content -LiteralPath $path -Raw -Encoding UTF8 | ConvertFrom-Json
  foreach ($key in @(
      "host_name", "tailscale_ip", "tripplanner_port", "health_tracker_port",
      "repo_root", "pb_dir", "loopback"
    )) {
    if ($null -eq $topo.$key -or [string]$topo.$key -eq "") {
      throw "topology.json missing $key"
    }
  }
  return $topo
}

function Get-TripPlannerProdBase([object]$Topology) {
  $t = $Topology
  if (-not $t) { $t = Get-TripPlannerTopology }
  return "http://$($t.tailscale_ip):$($t.tripplanner_port)"
}

function Get-TripPlannerPeerHealth([object]$Topology) {
  $t = $Topology
  if (-not $t) { $t = Get-TripPlannerTopology }
  return "http://$($t.loopback):$($t.health_tracker_port)/api/health"
}

function Join-TripPlannerPath([string]$Base, [string]$Child) {
  # Join-Path resolves the drive and throws when that drive is not mounted.
  # The production path is a string a rehearsal compares on a machine that
  # does not have the house share.
  $b = [string]$Base
  $c = [string]$Child
  if (-not $b) { return $c }
  $b = $b.TrimEnd('\', '/')
  if (-not $c) { return $b }
  $sep = '\'
  if (($b.IndexOf('/') -ge 0) -and ($b.IndexOf('\') -lt 0)) { $sep = '/' }
  return ($b + $sep + $c.TrimStart('\', '/'))
}

function Get-TripPlannerPbDir([object]$Topology) {
  $t = $Topology
  if (-not $t) { $t = Get-TripPlannerTopology }
  return (Join-TripPlannerPath ([string]$t.repo_root) ([string]$t.pb_dir))
}

function Show-TripPlannerHealth([string]$Base, [string]$PeerHealthUrl) {
  $tp = Invoke-RestMethod -Uri "$Base/api/health"
  Write-Host ("tripplanner " + ($tp | ConvertTo-Json -Compress))
  try {
    $ht = Invoke-RestMethod -Uri $PeerHealthUrl
    Write-Host ("health_tracker " + ($ht | ConvertTo-Json -Compress))
  } catch {
    Write-Host ("health_tracker WARN: " + $_.Exception.Message)
  }
}

function Connect-TripPlannerOps {
  param(
    [string]$Root = "",
    [string]$Base = "",
    [string]$PeerHealthUrl = ""
  )

  $topo = Get-TripPlannerTopology
  if (-not $Root) { $Root = $topo.repo_root }
  if (-not $Base) { $Base = Get-TripPlannerProdBase $topo }
  if (-not $PeerHealthUrl) { $PeerHealthUrl = Get-TripPlannerPeerHealth $topo }

  $pbRoot = Join-Path $Root "host"
  $tools = Join-Path $pbRoot "tools"
  $secretsScript = Join-Path $tools "secrets.ps1"
  if (-not (Test-Path -LiteralPath $secretsScript)) {
    $secretsScript = Join-Path $PSScriptRoot "secrets.ps1"
  }
  . $secretsScript
  $creds = Get-TripPlannerAdminCreds -Root $pbRoot

  $body = @{ identity = $creds.Email; password = $creds.Password } | ConvertTo-Json
  $auth = Invoke-RestMethod -Uri "$Base/api/collections/_superusers/auth-with-password" `
    -Method POST -Body $body -ContentType "application/json"
  $headers = @{ Authorization = $auth.token }

  return @{
    Root          = $Root
    PbRoot        = $pbRoot
    Tools         = $tools
    Base          = $Base
    PeerHealthUrl = $PeerHealthUrl
    Creds         = $creds
    Headers       = $headers
  }
}

function Get-TripPlannerFieldNames([string]$Base, $Headers, [string]$Collection) {
  $c = Invoke-RestMethod -Uri "$Base/api/collections/$Collection" -Headers $Headers
  @($c.fields | ForEach-Object { $_.name })
}

function Get-TripPlannerPushTokenAudit([string]$Base, $Headers, [string]$KeepPattern = "kelby") {
  $tok = Invoke-RestMethod -Uri "$Base/api/collections/push_tokens/records?perPage=200" -Headers $Headers
  $users = Invoke-RestMethod -Uri "$Base/api/collections/users/records?perPage=200" -Headers $Headers
  $userMap = @{}
  foreach ($u in $users.items) { $userMap[$u.id] = $u.email }
  $rows = @()
  $nonKelby = 0
  foreach ($t in $tok.items) {
    $email = $userMap[$t.user]
    if (-not $email) { $email = "?" }
    $rows += [pscustomobject]@{ Id = $t.id; User = $t.user; Email = $email; Enabled = $t.enabled }
    if ($email -notmatch $KeepPattern -and $t.enabled -ne $false -and $t.enabled -ne 0) {
      $nonKelby++
    }
  }
  return @{ Total = $tok.totalItems; Rows = $rows; NonKelby = $nonKelby }
}

function Initialize-TripPlannerDpapi {
  if (-not ("System.Security.Cryptography.ProtectedData" -as [type])) {
    Add-Type -AssemblyName System.Security
  }
}

function Protect-TripPlannerBytes([byte[]]$Bytes, [switch]$LocalMachine) {
  Initialize-TripPlannerDpapi
  $scope = [System.Security.Cryptography.DataProtectionScope]::CurrentUser
  if ($LocalMachine) {
    $scope = [System.Security.Cryptography.DataProtectionScope]::LocalMachine
  }
  return [System.Security.Cryptography.ProtectedData]::Protect($Bytes, $null, $scope)
}

function Unprotect-TripPlannerBytes([byte[]]$Blob) {
  Initialize-TripPlannerDpapi
  try {
    return [System.Security.Cryptography.ProtectedData]::Unprotect(
      $Blob, $null, [System.Security.Cryptography.DataProtectionScope]::CurrentUser)
  } catch {
    return [System.Security.Cryptography.ProtectedData]::Unprotect(
      $Blob, $null, [System.Security.Cryptography.DataProtectionScope]::LocalMachine)
  }
}

function Protect-TripPlannerText([string]$Plain, [switch]$LocalMachine) {
  $bytes = [System.Text.Encoding]::UTF8.GetBytes($Plain)
  return [Convert]::ToBase64String((Protect-TripPlannerBytes -Bytes $bytes -LocalMachine:$LocalMachine))
}

function Unprotect-TripPlannerText([string]$Stored) {
  $plain = Unprotect-TripPlannerBytes ([Convert]::FromBase64String($Stored.Trim()))
  return [System.Text.Encoding]::UTF8.GetString($plain)
}

function Register-TripPlannerTask {
  param(
    [Parameter(Mandatory = $true)][string]$TaskName,
    [Parameter(Mandatory = $true)]$Action,
    [Parameter(Mandatory = $true)]$Trigger,
    [Parameter(Mandatory = $true)]$Settings,
    [Parameter(Mandatory = $true)]$Principal
  )
  Register-ScheduledTask -TaskName $TaskName -Action $Action -Trigger $Trigger `
    -Settings $Settings -Principal $Principal -Force | Out-Null
}
