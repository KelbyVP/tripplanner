# Idempotently configure Cloudflare Tunnel ingress rules for TripPlanner.
# ASCII only. Reads public_hostname and backend origin from topology.json via
# ops-common.ps1 without hardcoding any host address or port.
#
# Inserts two ordered rules before the final catch-all `- service:` rule:
#   1. hostname: <public_hostname>, path: ^/_/, service: http_status:403
#   2. hostname: <public_hostname>, service: <Get-TripPlannerProdBase>
# Leaves every other hostname in config.yml untouched.

param(
  [string]$ConfigPath = "",
  [switch]$DryRun
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
$publicHost = [string]$topo.public_hostname
if (-not $publicHost) {
  Write-Host "FAIL topology.json missing public_hostname"
  exit 1
}
$prodBase = Get-TripPlannerProdBase $topo

if (-not $ConfigPath) {
  $candidates = @(
    "C:\ProgramData\cloudflared\config.yml",
    (Join-Path $env:USERPROFILE ".cloudflared\config.yml")
  )
  foreach ($c in $candidates) {
    if ($c -and (Test-Path -LiteralPath $c)) {
      $ConfigPath = $c
      break
    }
  }
}
if (-not $ConfigPath -or -not (Test-Path -LiteralPath $ConfigPath)) {
  Write-Host "FAIL cloudflared config.yml not found at $ConfigPath"
  exit 1
}

$raw = [System.IO.File]::ReadAllText($ConfigPath)
$eol = "`n"
if ($raw.Contains("`r`n")) { $eol = "`r`n" }
$lines = $raw -split "\r?\n"

$ingressIdx = -1
for ($i = 0; $i -lt $lines.Count; $i++) {
  if ($lines[$i] -match '^\s*ingress\s*:\s*$') {
    $ingressIdx = $i
    break
  }
}
if ($ingressIdx -lt 0) {
  Write-Host "FAIL config.yml has no ingress: block"
  exit 1
}

$prefix = @()
for ($i = 0; $i -le $ingressIdx; $i++) { $prefix += $lines[$i] }

$items = @()
$cur = @()
$tail = @()
$inTail = $false
for ($i = $ingressIdx + 1; $i -lt $lines.Count; $i++) {
  $line = $lines[$i]
  if (-not $inTail -and $line -match '^[A-Za-z0-9_-]+\s*:') {
    $inTail = $true
  }
  if ($inTail) {
    $tail += $line
    continue
  }
  if ($line -match '^\s*-\s+') {
    if ($cur.Count -gt 0) { $items += ,$cur }
    $cur = @($line)
  } else {
    if ($cur.Count -gt 0) { $cur += $line }
    else { $prefix += $line }
  }
}
if ($cur.Count -gt 0) { $items += ,$cur }

$kept = @()
$catchAll = $null
foreach ($block in $items) {
  $joined = ($block -join "`n")
  $hostMatch = [regex]::Match($joined, '(?m)^\s*-?\s*hostname\s*:\s*(\S+)\s*$')
  if ($hostMatch.Success) {
    $h = $hostMatch.Groups[1].Value.Trim('"', "'")
    if ($h.Equals($publicHost, [System.StringComparison]::OrdinalIgnoreCase)) {
      continue
    }
    $kept += ,$block
    continue
  }
  if ($null -eq $catchAll -and $joined -match '(?m)^\s*-\s*service\s*:') {
    $catchAll = $block
  } else {
    $kept += ,$block
  }
}
if ($null -eq $catchAll) {
  $catchAll = @("  - service: http_status:404")
}

$adminBlock = @(
  "  - hostname: $publicHost",
  "    path: ^/_/",
  "    service: http_status:403"
)
$apiBlock = @(
  "  - hostname: $publicHost",
  "    service: $prodBase"
)

$outLines = @()
$outLines += $prefix
foreach ($b in $kept) {
  foreach ($l in $b) {
    if ($l -ne "") { $outLines += $l }
  }
}
$outLines += $adminBlock
$outLines += $apiBlock
foreach ($l in $catchAll) {
  if ($l -ne "") { $outLines += $l }
}
foreach ($l in $tail) { $outLines += $l }

$rendered = ($outLines -join $eol).TrimEnd() + $eol
if ($rendered -ceq $raw) {
  Write-Host "UNCHANGED $ConfigPath ($publicHost)"
  exit 0
}
if ($DryRun) {
  Write-Host $rendered
  exit 0
}

[System.IO.File]::WriteAllText($ConfigPath, $rendered, (New-Object System.Text.UTF8Encoding $false))
Write-Host "UPDATED $ConfigPath ($publicHost -> $prodBase, ^/_/ -> http_status:403)"
exit 0
