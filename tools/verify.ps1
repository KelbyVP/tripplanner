#requires -Version 5.1
<#
.SYNOPSIS
  Single gate for TripPlanner - Briefs 01-05 (access, reminders, entry, cash, timeline).

  ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a UTF-8
  em dash decodes to a curly quote that terminates a string early and breaks
  parsing. Do not put non-ASCII characters in this file.

.DESCRIPTION
  Superuser is created BEFORE serve (no installer browser).
  Fresh temp data dir every run. Fail closed if summary cannot be parsed.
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

if (-not (Test-Path $PbExe)) { Write-Fail "pocketbase.exe missing at $PbExe - download 0.39.5 into pb\" }
if (-not (Test-Path $MigDir)) { Write-Fail "migrations missing at $MigDir" }

Ensure-Dir $TmpRoot
if (Test-Path $DataDir) { Remove-Item -Recurse -Force $DataDir }
Ensure-Dir $DataDir

Get-NetTCPConnection -LocalPort $Port -ErrorAction SilentlyContinue |
  ForEach-Object {
    try { Stop-Process -Id $_.OwningProcess -Force -ErrorAction SilentlyContinue } catch {}
  }

$migFiles = @(Get-ChildItem $MigDir -Filter "*.js" | Sort-Object Name)
$migCount = $migFiles.Count
if ($migCount -lt 1) { Write-Fail "no migration files in $MigDir" }

# Superuser BEFORE serve - prevents installer browser popup.
& $PbExe superuser upsert $AdminEmail $AdminPassword --dir $DataDir | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Fail "superuser upsert failed (before serve)" }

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


  # Brief 03: Escape party dry-run (no live :8091) - both keys + aliases required.
  $dryOut = Join-Path $TmpRoot "escape-dry-out.txt"
  $dryErr = Join-Path $TmpRoot "escape-dry-err.txt"
  $dryProc = Start-Process -FilePath "node" `
    -ArgumentList @("tools/seed-escape-deadlines.mjs", "--dry-run") `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $dryOut -RedirectStandardError $dryErr `
    -PassThru -NoNewWindow -Wait
  if ($dryProc.ExitCode -ne 0) {
    $dryText = ""
    if (Test-Path $dryOut) { $dryText = Get-Content $dryOut -Raw }
    if (Test-Path $dryErr) { $dryText += "`n" + (Get-Content $dryErr -Raw) }
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $dryText
    Write-Fail "Escape party dry-run failed (both ESCAPE_PARTY_KEYS + aliases required)"
  }

  # Brief 03: pack JSON vs JS twin must match (fail closed).
  $syncOut = Join-Path $TmpRoot "sync-entry-out.txt"
  $syncErr = Join-Path $TmpRoot "sync-entry-err.txt"
  $syncProc = Start-Process -FilePath "node" `
    -ArgumentList @("tools/sync-entry-pack.mjs") `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $syncOut -RedirectStandardError $syncErr `
    -PassThru -NoNewWindow -Wait
  if ($syncProc.ExitCode -ne 0) {
    $syncText = ""
    if (Test-Path $syncOut) { $syncText = Get-Content $syncOut -Raw }
    if (Test-Path $syncErr) { $syncText += "`n" + (Get-Content $syncErr -Raw) }
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $syncText
    Write-Fail "entry pack JSON/JS twin drift (sync-entry-pack failed)"
  }

  # Brief 04: cash defaults pack twin must match (fail closed).
  $cashSyncOut = Join-Path $TmpRoot "sync-cash-out.txt"
  $cashSyncErr = Join-Path $TmpRoot "sync-cash-err.txt"
  $cashSyncProc = Start-Process -FilePath "node" `
    -ArgumentList @("tools/sync-cash-defaults.mjs") `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $cashSyncOut -RedirectStandardError $cashSyncErr `
    -PassThru -NoNewWindow -Wait
  if ($cashSyncProc.ExitCode -ne 0) {
    $cashSyncText = ""
    if (Test-Path $cashSyncOut) { $cashSyncText = Get-Content $cashSyncOut -Raw }
    if (Test-Path $cashSyncErr) { $cashSyncText += "`n" + (Get-Content $cashSyncErr -Raw) }
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $cashSyncText
    Write-Fail "cash pack JSON/JS twin drift (sync-cash-defaults failed)"
  }

  $testOut = Join-Path $TmpRoot "test-out.txt"
  $testErr = Join-Path $TmpRoot "test-err.txt"
  # Isolation + pure evaluator + reminder integration + entry + cash + timeline (against this temp PB).
  # Explicit file list only - do not glob tests/** (Brief 05 K: verify.ps1 path).
  $testProc = Start-Process -FilePath "node" `
    -ArgumentList @("--test", "--test-reporter=tap", "tests/access/isolation.test.js", "tests/reminders/evaluate.test.js", "tests/reminders/pr3_wire.test.js", "tests/reminders/integration.test.js", "tests/entry/entry_rules.test.js", "tests/entry/seed_bundle.test.js", "tests/cash/cash_planner.test.js", "tests/cash/integration.test.js", "tests/timeline/timeline.test.js") `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $testOut -RedirectStandardError $testErr `
    -PassThru -NoNewWindow -Wait

  $outText = ""
  if (Test-Path $testOut) { $outText = Get-Content $testOut -Raw }
  if (Test-Path $testErr) { $outText += "`n" + (Get-Content $testErr -Raw) }

  # Fail closed: require parseable pass/fail counts. Never invent "15".
  $passAssert = $null
  $failAssert = $null
  $testsRun = $null
  if ($outText -match '(?m)(?:^#\s*)?pass\s+(\d+)') { $passAssert = [int]$Matches[1] }
  if ($outText -match '(?m)(?:^#\s*)?fail\s+(\d+)') { $failAssert = [int]$Matches[1] }
  if ($outText -match '(?m)(?:^#\s*)?tests\s+(\d+)') { $testsRun = [int]$Matches[1] }

  if ($null -eq $passAssert -or $null -eq $failAssert -or $null -eq $testsRun) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $outText
    Write-Fail "could not parse node:test pass/fail/tests summary (fail closed)"
  }

  # All tests must pass; count must match (no magic "15").
  if (
    $testProc.ExitCode -ne 0 -or
    $failAssert -ne 0 -or
    $testsRun -lt 1 -or
    $passAssert -ne $testsRun
  ) {
    $reason = "tests failed (pass=$passAssert fail=$failAssert tests=$testsRun exit=$($testProc.ExitCode))"
    if ($outText -match "not ok \d+ - ([^\r\n]+)") {
      $reason = $Matches[1].Trim()
    } elseif ($outText -match "Error: ([^\r\n]+)") {
      $reason = $Matches[1].Trim()
    }
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $outText
    Write-Fail $reason
  }

  # Collection rule audit (must succeed).
  $colPass = 0
  $colTotal = 0
  try {
    $loginBody = @{ identity = $AdminEmail; password = $AdminPassword } | ConvertTo-Json
    $login = Invoke-RestMethod -Uri "$baseUrl/api/collections/_superusers/auth-with-password" `
      -Method POST -Body $loginBody -ContentType "application/json"
    $headers = @{ Authorization = $login.token }
    $cols = Invoke-RestMethod -Uri "$baseUrl/api/collections?perPage=200" -Headers $headers
    foreach ($c in $cols.items) {
      if ($c.name -like "_*") { continue }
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
  } catch {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Fail ("collection rule audit failed: " + $_.Exception.Message)
  }

  if ($colTotal -lt 1) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Fail "collection rule audit found zero collections"
  }
  if ($colPass -ne $colTotal) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Fail "collections with open rules: $colPass/$colTotal ruled"
  }

  Write-Host ("PASS  migrations {0}/{0}  collections {1}/{1} ruled  assertions {2}/{2}" -f $migCount, $colPass, $passAssert)
  $exitCode = 0
} finally {
  Pop-Location
  try { Stop-Process -Id $pbProc.Id -Force -ErrorAction SilentlyContinue } catch {}
  Start-Sleep -Milliseconds 300
  try {
    if (Test-Path $DataDir) { Remove-Item -Recurse -Force $DataDir -ErrorAction SilentlyContinue }
    if ($exitCode -eq 0) {
      # Leave nothing behind on success, including the scratch root itself.
      Remove-Item -Recurse -Force $TmpRoot -ErrorAction SilentlyContinue
    } else {
      Write-Host "logs kept in $TmpRoot"
    }
  } catch {}
}

exit $exitCode
