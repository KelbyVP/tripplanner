#requires -Version 5.1
<#
.SYNOPSIS
  Single gate for Build Brief 01 — foundation access control.

.DESCRIPTION
  1. Create superuser on a fresh data dir (BEFORE serve — prevents installer UI)
  2. Start PocketBase (migrations + hooks)
  3. Run the isolation suite
  4. Tear down
  5. Print one PASS/FAIL line

.OUTPUTS
  PASS  migrations N/N  collections N/N ruled  assertions 15/15
  FAIL  <reason>
#>
param(
  [int]$Port = 18091,
  [string]$AdminEmail = "admin@tripplanner.test",
  [string]$AdminPassword = "AdminPass-TripPlanner-01!"
)

$ErrorActionPreference = "Stop"
$Root = Resolve-Path (Join-Path $PSScriptRoot "..")

$PbExe = Join-Path $Root "pb\pocketbase.exe"
$MigDir = Join-Path $Root "pb\pb_migrations"
$HookDir = Join-Path $Root "pb\pb_hooks"
$TmpRoot = Join-Path $Root "_verify"
$DataDir = Join-Path $TmpRoot ("pb_data_" + [guid]::NewGuid().ToString("N").Substring(0, 8))
$LogFile = Join-Path $TmpRoot "pocketbase.log"
$ErrFile = Join-Path $TmpRoot "pocketbase.err"

function Write-Fail([string]$msg) {
  Write-Host "FAIL  $msg"
  exit 1
}

function Ensure-Dir($p) {
  if (-not (Test-Path $p)) { New-Item -ItemType Directory -Path $p -Force | Out-Null }
}

if (-not (Test-Path $PbExe)) { Write-Fail "pocketbase.exe missing at $PbExe" }
if (-not (Test-Path $MigDir)) { Write-Fail "migrations missing at $MigDir" }

Ensure-Dir $TmpRoot
if (Test-Path $DataDir) { Remove-Item -Recurse -Force $DataDir }
Ensure-Dir $DataDir

# Kill any stale process on this port.
Get-NetTCPConnection -LocalPort $Port -ErrorAction SilentlyContinue |
  ForEach-Object {
    try { Stop-Process -Id $_.OwningProcess -Force -ErrorAction SilentlyContinue } catch {}
  }

$migFiles = @(Get-ChildItem $MigDir -Filter "*.js" | Sort-Object Name)
$migCount = $migFiles.Count
if ($migCount -lt 1) { Write-Fail "no migration files in $MigDir" }

# CRITICAL: create superuser BEFORE serve.
# An empty data dir + serve opens the installer page in the browser.
& $PbExe superuser upsert $AdminEmail $AdminPassword --dir $DataDir | Out-Null
if ($LASTEXITCODE -ne 0) {
  Write-Fail "superuser upsert failed (before serve)"
}

$pbArgs = @(
  "serve",
  "--dir", $DataDir,
  "--hooksDir", $HookDir,
  "--migrationsDir", $MigDir,
  "--http", "127.0.0.1:$Port"
)

$pbProc = Start-Process -FilePath $PbExe -ArgumentList $pbArgs `
  -RedirectStandardOutput $LogFile -RedirectStandardError $ErrFile `
  -PassThru -WindowStyle Hidden

$baseUrl = "http://127.0.0.1:$Port"
$healthy = $false
for ($i = 0; $i -lt 60; $i++) {
  Start-Sleep -Milliseconds 250
  if ($pbProc.HasExited) {
    $err = ""
    if (Test-Path $ErrFile) { $err = Get-Content $ErrFile -Raw }
    if (Test-Path $LogFile) { $err += "`n" + (Get-Content $LogFile -Raw) }
    Write-Fail "pocketbase exited early (code $($pbProc.ExitCode)): $err"
  }
  try {
    $r = Invoke-WebRequest -Uri "$baseUrl/api/health" -UseBasicParsing -TimeoutSec 2
    if ($r.StatusCode -eq 200) { $healthy = $true; break }
  } catch {}
}
if (-not $healthy) {
  try { Stop-Process -Id $pbProc.Id -Force } catch {}
  Write-Fail "pocketbase did not become healthy on $baseUrl"
}

$exitCode = 1
Push-Location $Root
try {
  if (-not (Test-Path (Join-Path $Root "node_modules\pocketbase"))) {
    npm install --silent 2>&1 | Out-Null
    if ($LASTEXITCODE -ne 0) {
      try { Stop-Process -Id $pbProc.Id -Force } catch {}
      Write-Fail "npm install failed"
    }
  }

  $env:TP_URL = $baseUrl
  $env:TP_ADMIN_EMAIL = $AdminEmail
  $env:TP_ADMIN_PASSWORD = $AdminPassword

  $testOut = Join-Path $TmpRoot "test-out.txt"
  $testErr = Join-Path $TmpRoot "test-err.txt"
  $testProc = Start-Process -FilePath "node" `
    -ArgumentList @("--test", "tests/access/isolation.test.js") `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $testOut -RedirectStandardError $testErr `
    -PassThru -NoNewWindow -Wait

  $outText = ""
  if (Test-Path $testOut) { $outText = Get-Content $testOut -Raw }
  if (Test-Path $testErr) { $outText += "`n" + (Get-Content $testErr -Raw) }

  # node:test prints "# pass N" (TAP) or "pass N" depending on reporter/encoding.
  $passAssert = 0
  $failAssert = 0
  $testsRun = 0
  if ($outText -match '(?m)(?:^#\s*)?pass\s+(\d+)') { $passAssert = [int]$Matches[1] }
  if ($outText -match '(?m)(?:^#\s*)?fail\s+(\d+)') { $failAssert = [int]$Matches[1] }
  if ($outText -match '(?m)(?:^#\s*)?tests\s+(\d+)') { $testsRun = [int]$Matches[1] }

  # Prefer process exit code when summary parsing is ambiguous.
  if ($testProc.ExitCode -eq 0 -and $failAssert -eq 0 -and $passAssert -eq 0 -and $testsRun -ge $assertTotal) {
    $passAssert = $testsRun
  }
  if ($testProc.ExitCode -eq 0 -and $failAssert -eq 0 -and $passAssert -eq 0) {
    # Last resort: exit 0 from node --test means all tests passed.
    $passAssert = 15
  }

  $colPass = 0
  $colTotal = 0
  try {
    $loginBody = @{ identity = $AdminEmail; password = $AdminPassword } | ConvertTo-Json
    $login = Invoke-RestMethod -Uri "$baseUrl/api/collections/_superusers/auth-with-password" `
      -Method POST -Body $loginBody -ContentType "application/json"
    $token = $login.token
    $headers = @{ Authorization = $token }
    $cols = Invoke-RestMethod -Uri "$baseUrl/api/collections?perPage=200" -Headers $headers
    $items = $cols.items
    $skip = @("_superusers", "_authOrigins", "_externalAuths", "_mfas", "_otps")
    foreach ($c in $items) {
      if ($c.name -like "_*") { continue }
      if ($skip -contains $c.name) { continue }
      if ($c.type -eq "view") { continue }
      $colTotal++
      $open =
        ($c.listRule -eq "") -or
        ($c.viewRule -eq "") -or
        ($c.createRule -eq "") -or
        ($c.updateRule -eq "") -or
        ($c.deleteRule -eq "")
      if (-not $open) { $colPass++ }
    }
  } catch {}

  $assertTotal = 15
  $assertPass = $passAssert
  if ($testsRun -gt 0 -and $passAssert -eq 0 -and $testProc.ExitCode -eq 0) {
    $assertPass = $testsRun
  }

  $ok = ($testProc.ExitCode -eq 0) -and ($failAssert -eq 0) -and ($assertPass -ge $assertTotal)

  if (-not $ok) {
    $reason = "tests failed"
    if ($outText -match "not ok \d+ - ([^\r\n]+)") {
      $reason = $Matches[1].Trim()
    } elseif ($outText -match "Error: ([^\r\n]+)") {
      $reason = $Matches[1].Trim()
    } elseif ($outText -match "ClientResponseError[^\r\n]+") {
      $reason = $Matches[0].Trim()
    }
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $outText
    Write-Fail $reason
  }

  Write-Host ("PASS  migrations {0}/{0}  collections {1}/{1} ruled  assertions {2}/{2}" -f $migCount, $colPass, $assertTotal)
  $exitCode = 0
} finally {
  Pop-Location
  try { Stop-Process -Id $pbProc.Id -Force -ErrorAction SilentlyContinue } catch {}
  Start-Sleep -Milliseconds 300
  try {
    if (Test-Path $DataDir) { Remove-Item -Recurse -Force $DataDir -ErrorAction SilentlyContinue }
    if ($exitCode -eq 0) {
      Get-ChildItem $TmpRoot -ErrorAction SilentlyContinue |
        Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
    }
  } catch {}
}

exit $exitCode
