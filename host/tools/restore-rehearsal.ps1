#requires -Version 5.1
<#
.SYNOPSIS
  Restore rehearsal on a pb_data copy. ASCII only (Windows PowerShell 5.1).

.DESCRIPTION
  Copy a dated pb_data tree to scratch and serve it on a third port,
  never the health-tracker port and never the production port. A.5 is
  counts and id hashes vs the content manifest, check-foundation.ps1
  healthy on production, and the health tracker still answers.
  Rollback is a pb_data copy, never a PocketBase down.
  Never write production. Never stop the health tracker or production.
#>
param(
  [string]$CopyPath = "",
  [int]$Port = 0,
  [string]$ManifestPath = "",
  [string]$ProdUrl = "",
  [string]$HealthTrackerUrl = "",
  [string]$AdminEmail = "",
  [string]$AdminPassword = "",
  [string]$OutPath = "",
  [string]$PbRoot = ""
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ops-common.ps1")
$topo = Get-TripPlannerTopology
if (-not $ProdUrl) { $ProdUrl = Get-TripPlannerProdBase $topo }
if (-not $HealthTrackerUrl) { $HealthTrackerUrl = "http://$($topo.loopback):$($topo.health_tracker_port)" }

# The one spin-up in this repo. Serve-and-wait lives in Start-LocalPocketBase;
# this script was its third copy until Brief 13. ASCII only, both files.
. (Join-Path $PSScriptRoot "pb-local.ps1")

$script:pbProc = $null
$script:Scratch = ""

function Stop-Rehearsal {
  if ($script:pbProc -and $script:pbProc.Id) {
    try { Stop-Process -Id $script:pbProc.Id -Force -ErrorAction SilentlyContinue } catch {}
  }
  if ($script:Scratch -and (Test-Path -LiteralPath $script:Scratch)) {
    try { Remove-Item -LiteralPath $script:Scratch -Recurse -Force -ErrorAction SilentlyContinue } catch {}
  }
}

function Write-Fail([string]$msg) {
  Stop-Rehearsal
  Write-Host "FAIL  $msg"
  exit 1
}

function Normalize-Dir([string]$p) {
  return (($p -replace '/', '\').TrimEnd('\')).ToLowerInvariant()
}

# Two levels: this script lives in host\tools\, so the repository root is two
# directories up. One level was right while it lived in tools\ and became
# host\ at the Keel refile, which sent the default manifest to host\docs\ and
# the PocketBase root to host\host\.
$Root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$Mjs = Join-Path $PSScriptRoot "restore-rehearsal.mjs"
$Foundation = Join-Path $PSScriptRoot "check-foundation.ps1"

if (-not $CopyPath) { $CopyPath = [string]$env:TP_REHEARSAL_COPY }
if ($Port -lt 1 -and $env:TP_REHEARSAL_PORT) {
  $Port = [int]$env:TP_REHEARSAL_PORT
}

if ($Port -eq [int]$topo.health_tracker_port) {
  Write-Fail ("refusing Health Tracker port " + $topo.health_tracker_port)
}
if ($Port -eq [int]$topo.tripplanner_port) {
  Write-Fail ("refusing production port " + $topo.tripplanner_port + " as rehearsal port")
}
if ($Port -lt 1 -or $Port -gt 65535) { Write-Fail "rehearsal port required" }

if (-not $CopyPath) { Write-Fail "copy path required" }
$prodData = Join-TripPlannerPath (Get-TripPlannerPbDir $topo) "pb_data"
if ((Normalize-Dir $CopyPath) -eq (Normalize-Dir $prodData)) {
  Write-Fail "refusing to serve production pb_data"
}
try {
  $full = [System.IO.Path]::GetFullPath($CopyPath)
  if ((Normalize-Dir $full) -eq (Normalize-Dir $prodData)) {
    Write-Fail "refusing to serve production pb_data"
  }
} catch {}
if (-not (Test-Path -LiteralPath $CopyPath)) {
  Write-Fail ("missing copy path: " + $CopyPath)
}
$resolved = (Resolve-Path -LiteralPath $CopyPath).Path
if ((Normalize-Dir $resolved) -eq (Normalize-Dir $prodData)) {
  Write-Fail "refusing to serve production pb_data"
}
if (Test-Path -LiteralPath $prodData) {
  $resolvedProd = (Resolve-Path -LiteralPath $prodData).Path
  if ((Normalize-Dir $resolved) -eq (Normalize-Dir $resolvedProd)) {
    Write-Fail "refusing to serve production pb_data"
  }
}
if (-not (Test-Path -LiteralPath (Join-Path $CopyPath "data.db"))) {
  Write-Fail "copy path missing data.db"
}

if (-not $ManifestPath) { $ManifestPath = [string]$env:TP_CONTENT_MANIFEST }
if (-not $ManifestPath) {
  # Depths 2, 3 and 4 are superseded. depth-5
  # (docs/phase-a-depth5-2026-08-25.md, written after 016 reached
  # production) is the current live manifest.
  $ManifestPath = Join-Path $Root "docs\phase-a-depth5-2026-08-25.md"
}
if (-not (Test-Path -LiteralPath $ManifestPath)) {
  Write-Fail ("unreadable manifest: " + $ManifestPath)
}
if (-not (Test-Path -LiteralPath $Mjs)) { Write-Fail ("missing " + $Mjs) }
if (-not (Test-Path -LiteralPath $Foundation)) { Write-Fail ("missing " + $Foundation) }

if (-not $PbRoot) { $PbRoot = Join-Path $Root "host" }
$PbExe = Join-Path $PbRoot "pocketbase.exe"
$HookDir = Join-Path $PbRoot "pb_hooks"
if (-not (Test-Path -LiteralPath $PbExe)) { Write-Fail ("missing " + $PbExe) }

if (-not $AdminEmail) { $AdminEmail = [string]$env:TP_ADMIN_EMAIL }
if (-not $AdminPassword) { $AdminPassword = [string]$env:TP_ADMIN_PASSWORD }
if (-not $AdminEmail -or -not $AdminPassword) {
  $secretsHelper = Join-Path $PSScriptRoot "secrets.ps1"
  if (Test-Path $secretsHelper) {
    . $secretsHelper
    try {
      $creds = Get-TripPlannerAdminCreds -Root $PbRoot
      if (-not $AdminEmail) { $AdminEmail = [string]$creds.Email }
      if (-not $AdminPassword) { $AdminPassword = [string]$creds.Password }
    } catch {}
  }
}
if (-not $AdminEmail -or -not $AdminPassword) {
  Write-Fail "TP_ADMIN_EMAIL and TP_ADMIN_PASSWORD required"
}

$node = Get-Command node -ErrorAction SilentlyContinue
if (-not $node) { Write-Fail "node is missing" }

$script:Scratch = Join-Path $env:TEMP ("tp-rehearsal-" + [guid]::NewGuid().ToString("N").Substring(0, 8))
if (Test-Path -LiteralPath $script:Scratch) {
  Remove-Item -LiteralPath $script:Scratch -Recurse -Force
}
New-Item -ItemType Directory -Path $script:Scratch -Force | Out-Null
Get-ChildItem -LiteralPath $CopyPath -Force | Copy-Item -Destination $script:Scratch -Recurse -Force

# Empty migrations dir so serve does not apply worktree JS that production has not.
$emptyMig = Join-Path $script:Scratch "_rehearsal_migrations"
New-Item -ItemType Directory -Path $emptyMig -Force | Out-Null
$LogFile = Join-Path $script:Scratch "rehearsal-out.log"
$ErrFile = Join-Path $script:Scratch "rehearsal-err.log"
$rehearsalUrl = "http://127.0.0.1:$Port"
# -SkipSuperuser is load-bearing: this serves a restored copy of production and
# asserts it is intact, so it must not write a row of its own. Every argument
# goes by name - Windows PowerShell 5.1 would bind a bare switch positionally.
# The health-tracker and production port refusals above run before this line, which matters because the
# shared spin-up frees its port by stopping whatever holds it.
try {
  $inst = Start-LocalPocketBase `
    -PbExe $PbExe -DataDir $script:Scratch -MigDir $emptyMig -HookDir $HookDir `
    -Port $Port -AdminEmail $AdminEmail -AdminPassword $AdminPassword `
    -LogFile $LogFile -ErrFile $ErrFile `
    -HealthAttempts 80 -SkipSuperuser
  $script:pbProc = $inst.Process
  $rehearsalUrl = $inst.BaseUrl
} catch {
  Write-Fail ("rehearsal " + $_.Exception.Message)
}

$env:TP_URL = $rehearsalUrl
$env:TP_REHEARSAL_PORT = [string]$Port
$env:TP_REHEARSAL_COPY = $CopyPath
$env:TP_CONTENT_MANIFEST = $ManifestPath
$env:TP_ADMIN_EMAIL = $AdminEmail
$env:TP_ADMIN_PASSWORD = $AdminPassword
$env:TP_PROD_URL = $ProdUrl
$env:TP_HEALTH_TRACKER_URL = $HealthTrackerUrl

$nodeArgs = @(
  $Mjs,
  "--copy", $CopyPath,
  "--port", [string]$Port,
  "--url", $rehearsalUrl,
  "--manifest", $ManifestPath,
  "--prod-url", $ProdUrl,
  "--health-tracker-url", $HealthTrackerUrl,
  "--foundation-script", $Foundation
)
if ($OutPath) { $nodeArgs += @("--out", $OutPath) }

& node @nodeArgs
$code = $LASTEXITCODE
Stop-Rehearsal
if ($null -eq $code) { Write-Fail "node did not return an exit code" }
exit $code
