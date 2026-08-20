#requires -Version 5.1
<#
.SYNOPSIS
  Single gate for TripPlanner - Briefs 01-09 (access, reminders, entry, cash,
  timeline, packing, artwork, captions). UI Brief 06 is separate.

  ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a UTF-8
  em dash decodes to a curly quote that terminates a string early and breaks
  parsing. Do not put non-ASCII characters in this file.

.DESCRIPTION
  Superuser is created BEFORE serve (no installer browser).
  Fresh temp data dir every run. Fail closed if summary cannot be parsed.

  Coverage floor is 99 percent lines and 95 percent branches (CLAUDE.md). Override with
  -MinLineCoverage / -MinBranchCoverage to measure without gating. Do not lower the
  defaults in this file to make a red gate green.
#>
param(
  [int]$Port = 18091,
  [string]$AdminEmail = "admin@tripplanner.test",
  [string]$AdminPassword = "AdminPass-TripPlanner-01!",
  [double]$MinLineCoverage = 99,
  [double]$MinBranchCoverage = 95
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

# Live unset is null. A closed template is null. Some APIs emit "".
function Test-ClosedRule($v) {
  return ($null -eq $v) -or ($v -eq "")
}

function Test-SameRule($live, $want) {
  if (Test-ClosedRule $want) { return (Test-ClosedRule $live) }
  return $live -eq $want
}

function Ensure-Dir($p) {
  if (-not (Test-Path $p)) { New-Item -ItemType Directory -Path $p -Force | Out-Null }
}

function Assert-PackTwin {
  param(
    [string]$Script,
    [string]$Fail,
    [string]$LogName
  )
  $out = Join-Path $TmpRoot ($LogName + "-out.txt")
  $err = Join-Path $TmpRoot ($LogName + "-err.txt")
  $proc = Start-Process -FilePath "node" `
    -ArgumentList @($Script) `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $out -RedirectStandardError $err `
    -PassThru -NoNewWindow -Wait
  if ($proc.ExitCode -ne 0) {
    $text = ""
    if (Test-Path $out) { $text = Get-Content $out -Raw }
    if (Test-Path $err) { $text += "`n" + (Get-Content $err -Raw) }
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $text
    Write-Fail $Fail
  }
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

# PocketBase sorts by filename. A unix-timestamp name runs after NNN_ files
# and can double-apply fields on a clean replay.
$numberedMigs = @($migFiles | Where-Object { $_.Name -match '^\d{3}_' })
if ($numberedMigs.Count -lt 1) {
  Write-Fail "no numbered NNN_ migration filenames in $MigDir"
}
$lastNumbered = ($numberedMigs | Sort-Object Name | Select-Object -Last 1).Name
$afterNumbered = @($migFiles | Where-Object { $_.Name -gt $lastNumbered })
if ($afterNumbered.Count -gt 0) {
  $afterNames = ($afterNumbered | ForEach-Object { $_.Name }) -join ", "
  Write-Fail ("migration filename sorts after numbered {0}: {1}" -f $lastNumbered, $afterNames)
}

# findCollectionByNameOrId by a generated hash id fails after a
# delete-and-recreate under a new name.
foreach ($mf in $migFiles) {
  $migText = Get-Content -LiteralPath $mf.FullName -Raw
  if ($migText -match 'findCollectionByNameOrId\([^)]*pbc_') {
    Write-Fail ("migration {0} resolves a collection by generated id" -f $mf.Name)
  }
  if ($migText -match 'findCollectionByNameOrId\([^)]*[A-Za-z]{2,5}_\d{6,}') {
    Write-Fail ("migration {0} resolves a collection by generated id" -f $mf.Name)
  }
}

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

  # Pack JSON vs JS twins must match (fail closed).
  $twins = @(
    @{ Script = "tools/sync-entry-pack.mjs"; Fail = "entry pack JSON/JS twin drift (sync-entry-pack failed)"; LogName = "sync-entry" },
    @{ Script = "tools/sync-cash-defaults.mjs"; Fail = "cash pack JSON/JS twin drift (sync-cash-defaults failed)"; LogName = "sync-cash" },
    @{ Script = "tools/sync-packing-climate.mjs"; Fail = "packing climate JSON/JS twin drift (sync-packing-climate failed)"; LogName = "sync-packing" },
    @{ Script = "tools/sync-artwork-styles.mjs"; Fail = "artwork pack JSON/JS twin drift (sync-artwork-styles failed)"; LogName = "sync-artwork" },
    @{ Script = "tools/sync-caption-voice.mjs"; Fail = "caption voice JSON/JS twin drift (sync-caption-voice failed)"; LogName = "sync-caption-voice" },
    @{ Script = "tools/sync-caption-facts.mjs"; Fail = "caption facts JSON/JS twin drift (sync-caption-facts failed)"; LogName = "sync-caption-facts" },
    @{ Script = "tools/sync-day-kinds.mjs"; Fail = "day_kinds pack JSON/JS twin drift (sync-day-kinds failed)"; LogName = "sync-day-kinds" },
    @{ Script = "tools/sync-place-kinds.mjs"; Fail = "place_kinds pack JSON/JS twin drift (sync-place-kinds failed)"; LogName = "sync-place-kinds" },
    @{ Script = "tools/sync-comfy-client.mjs"; Fail = "comfy-client vendored copy drift (sync-comfy-client failed)"; LogName = "sync-comfy-client" }
  )
  foreach ($t in $twins) {
    Assert-PackTwin -Script $t.Script -Fail $t.Fail -LogName $t.LogName
  }

  $testOut = Join-Path $TmpRoot "test-out.txt"
  $testErr = Join-Path $TmpRoot "test-err.txt"
  # Explicit file list only - do not glob tests/**.
  # Coverage is measured here, not by node's own --test-coverage-* thresholds.
  # Include globs, not a hand list. A file joins the measurement by existing.
  # Do not hand-roll a tree walk; node already accepts these globs.
  # tools/coverage-exempt.json holds per-file floors for files under 99/95.
  # Do not add a file to that list. Do not lower a floor.
  # The -MinLineCoverage / -MinBranchCoverage defaults in this file never move.
  $coverageIncludes = @(
    "pb/pb_hooks/**/*.js",
    "tools/**/*.{mjs,cjs}"
  )
  $coverageExcludes = @(
    "tests/**",
    "node_modules/**"
  )
  $testFiles = @(
    "tests/support/harness.test.js",
    "tests/access/isolation.test.js",
    "tests/access/collection_rules.test.js",
    "tests/access/schema_autodate.test.js",
    "tests/access/schema_cascade.test.js",
    "tests/access/schema_rules.test.js",
    "tests/access/schema_migrations.test.js",
    "tests/access/schema_published_media.test.js",
    "tests/access/schema_invites.test.js",
    "tests/access/schema_t6_conflicts.test.js",
    "tests/access/schema_notice_log.test.js",
    "tests/access/schema_backup_targets.test.js",
    "tests/access/schema_album_exclusions.test.js",
    "tests/access/schema_packing_item_states.test.js",
    "tests/access/album_exclusions_lib.test.js",
    "tests/access/album_exclusions_hook.test.js",
    "tests/access/invite_lib.test.js",
    "tests/access/invite_mint.test.js",
    "tests/access/register_lib.test.js",
    "tests/access/register_route.test.js",
    "tests/access/sync_push_lib.test.js",
    "tests/access/sync_push_route.test.js",
    "tests/access/days_offset_lib.test.js",
    "tests/access/days_offset_required.test.js",
    "tests/access/reference_route.test.js",
    "tests/access/license_fields.test.js",
    "tests/access/enrichment_schema.test.js",
    "tests/access/license_lib.test.js",
    "tests/access/reference_lib.test.js",
    "tests/access/after_write.test.js",
    "tests/access/dispatch_split.test.js",
    "tests/access/dispatch_lib.test.js",
    "tests/access/access_membership_lib.test.js",
    "tests/access/access_lib.test.js",
    "tests/access/access_model_hooks.test.js",
    "tests/access/access_model_save.test.js",
    "tests/access/conflict_participants.test.js",
    "tests/access/wired_pb_hooks.test.js",
    "tests/access/pack_twin.test.js",
    "tests/reminders/evaluate.test.js",
    "tests/reminders/pr3_wire.test.js",
    "tests/reminders/task_status_model_hook.test.js",
    "tests/reminders/status_derive_reject.test.js",
    "tests/reminders/eval_today.test.js",
    "tests/reminders/eval_lib_pure.test.js",
    "tests/reminders/eval_gaps.test.js",
    "tests/reminders/integration.test.js",
    "tests/reminders/eval_last_run.test.js",
    "tests/entry/entry_rules.test.js",
    "tests/entry/rules_gaps.test.js",
    "tests/entry/seed_bundle.test.js",
    "tests/cash/cash_planner.test.js",
    "tests/cash/planner_gaps.test.js",
    "tests/cash/integration.test.js",
    "tests/timeline/timeline.test.js",
    "tests/timeline/lib_gaps.test.js",
    "tests/timeline/segment_time_offset.test.js",
    "tests/timeline/day_kinds.test.js",
    "tests/timeline/place_kinds.test.js",
    "tests/timeline/segment_time.test.js",
    "tests/timeline/place_name.test.js",
    "tests/timeline/vehicle_name.test.js",
    "tests/timeline/day_kinds_read.test.js",
    "tests/timeline/road_trip.test.js",
    "tests/occasions/display_fields.test.js",
    "tests/packing/climate.test.js",
    "tests/packing/formality.test.js",
    "tests/packing/covers_gaps.test.js",
    "tests/packing/recommend_toy.test.js",
    "tests/packing/recommend_input.test.js",
    "tests/packing/recommend_stages_cd.test.js",
    "tests/packing/recommend_stages_ef.test.js",
    "tests/packing/recommend_stages_ghi.test.js",
    "tests/packing/merge.test.js",
    "tests/packing/prompts.test.js",
    "tests/packing/validate.test.js",
    "tests/packing/quota_target.test.js",
    "tests/packing/integration.test.js",
    "tests/packing/seed_tasks.test.js",
    "tests/packing/packing_state_lib.test.js",
    "tests/packing/sync_twin.test.js",
    "tests/artwork/style_pack.test.js",
    "tests/artwork/catalog.test.js",
    "tests/artwork/prompt_facts.test.js",
    "tests/artwork/prompt_resolve.test.js",
    "tests/artwork/prompt_fill.test.js",
    "tests/artwork/convert.test.js",
    "tests/artwork/integration_hooks.test.js",
    "tests/artwork/integration_request.test.js",
    "tests/artwork/worker_helpers.test.js",
    "tests/artwork/comfy_lifecycle.test.js",
    "tests/artwork/worker_lease.test.js",
    "tests/artwork/worker_queue.test.js",
    "tests/artwork/provider.test.js",
    "tests/artwork/export.test.js",
    "tests/artwork/worker_export.test.js",
    "tests/artwork/seed_request.test.js",
    "tests/artwork/days_request.test.js",
    "tests/artwork/occasions_request.test.js",
    "tests/artwork/occasion_subject_key.test.js",
    "tests/artwork/enqueue_fail_closed.test.js",
    "tests/artwork/coverage_gaps.test.js",
    "tests/artwork/tryon_consent.test.js",
    "tests/artwork/seed_client.test.js",
    "tests/caption/voice_pack.test.js",
    "tests/caption/facts_pack.test.js",
    "tests/caption/lib_punctuate.test.js",
    "tests/caption/lib_unique.test.js",
    "tests/caption/lib_prompt.test.js",
    "tests/caption/lib_fill.test.js",
    "tests/caption/lib_branches.test.js",
    "tests/caption/catalog.test.js",
    "tests/caption/integration_hooks.test.js",
    "tests/caption/days_enqueue.test.js",
    "tests/caption/enqueue_fail_closed.test.js",
    "tests/caption/integration_request.test.js",
    "tests/caption/worker_queue.test.js",
    "tests/caption/worker_lease.test.js",
    "tests/caption/provider.test.js",
    "tests/caption/export.test.js",
    "tests/caption/generate.test.js",
    "tests/pipeline/engine.test.js",
    "tests/pipeline/enqueue.test.js",
    "tests/pipeline/lifecycle.test.js",
    "tests/pipeline/lease.test.js",
    "tests/pipeline/worker.test.js",
    "tests/pipeline/review.test.js",
    "tests/pipeline/publish.test.js",
    "tests/pipeline/export_of.test.js",
    "tests/caption/coverage_gaps.test.js",
    "tests/shared/comfy_client.test.js",
    "tests/tools/generated_code.test.js",
    "tests/tools/deliver_notices.test.js",
    "tests/tools/coverage_include.test.js",
    "tests/tools/coverage_gaps.test.js",
    "tests/tools/cli_entries.test.js",
    "tests/tools/cli_bootstrap.test.js"
  )
  # One PocketBase. Parallel files race on artworks unique (subject_key, role).
  $nodeArgs = @("--test", "--test-reporter=tap", "--test-concurrency=1", "--experimental-test-coverage")
  foreach ($inc in $coverageIncludes) { $nodeArgs += "--test-coverage-include=$inc" }
  foreach ($exc in $coverageExcludes) { $nodeArgs += "--test-coverage-exclude=$exc" }
  $nodeArgs += $testFiles
  $testProc = Start-Process -FilePath "node" `
    -ArgumentList $nodeArgs `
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

  # Coverage gate. Floor: 99 percent lines, 95 percent branches (CLAUDE.md).
  # Fail closed: an unparseable "all files" row is a failure, not a pass.
  # Defaults never move. Exempted files use the floors in coverage-exempt.json.
  # A new file cannot join that list; an exempted number cannot go down.
  $lineCov = $null
  $branchCov = $null
  if ($outText -match '(?m)^#\s*all files\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)\s*\|') {
    $lineCov = [double]$Matches[1]
    $branchCov = [double]$Matches[2]
  }

  if ($null -eq $lineCov -or $null -eq $branchCov) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $outText
    Write-Fail "could not parse coverage 'all files' row (fail closed)"
  }

  $exemptFile = Join-Path $Root "tools\coverage-exempt.json"
  if (-not (Test-Path $exemptFile)) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Fail "coverage-exempt.json missing at $exemptFile"
  }
  $exemptJson = Get-Content $exemptFile -Raw -Encoding UTF8 | ConvertFrom-Json
  $exemptMap = @{}
  if ($null -ne $exemptJson) {
    foreach ($prop in $exemptJson.PSObject.Properties) {
      $exemptMap[([string]$prop.Name).Replace("\", "/")] = $prop.Value
    }
  }

  # Node prints basenames. Match an exemption by the last path segment.
  $exemptByBase = @{}
  foreach ($k in @($exemptMap.Keys)) {
    $norm = $k.Replace("\", "/")
    $slash = $norm.LastIndexOf("/")
    $base = if ($slash -ge 0) { $norm.Substring($slash + 1) } else { $norm }
    if ($exemptByBase.ContainsKey($base)) {
      try { Stop-Process -Id $pbProc.Id -Force } catch {}
      Write-Fail ("coverage-exempt.json has two entries for basename {0}" -f $base)
    }
    $exemptByBase[$base] = @{ Key = $k; Body = $exemptMap[$k] }
  }

  $offenders = @()
  $regressions = @()
  $seenBase = @{}
  foreach ($row in ($outText -split "`r?`n")) {
    if ($row -match '^#\s*(\S+\.(?:js|mjs|cjs))\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)\s*\|') {
      $f = $Matches[1].Trim().Replace("\", "/")
      $slash = $f.LastIndexOf("/")
      $base = if ($slash -ge 0) { $f.Substring($slash + 1) } else { $f }
      $l = [double]$Matches[2]
      $b = [double]$Matches[3]
      $seenBase[$base] = $true
      if ($exemptByBase.ContainsKey($base)) {
        $ex = $exemptByBase[$base].Body
        $minL = [double]$ex.line
        $minB = [double]$ex.branch
        # 0.5pt slack absorbs V8 table rounding. A real drop still fails.
        if (($l + 0.5) -lt $minL -or ($b + 0.5) -lt $minB) {
          $regressions += ("{0} line {1}/{2} branch {3}/{4}" -f $exemptByBase[$base].Key, $l, $minL, $b, $minB)
        }
      } elseif ($l -lt $MinLineCoverage -or $b -lt $MinBranchCoverage) {
        $offenders += ("{0} line {1} branch {2}" -f $base, $l, $b)
      }
    }
  }

  foreach ($base in @($exemptByBase.Keys)) {
    if (-not $seenBase.ContainsKey($base)) {
      $minL = [double]$exemptByBase[$base].Body.line
      $minB = [double]$exemptByBase[$base].Body.branch
      if ($minL -gt 0 -or $minB -gt 0) {
        $regressions += ("{0} missing from coverage report (ratchet line {1} branch {2})" -f $exemptByBase[$base].Key, $minL, $minB)
      }
    }
  }

  if ($regressions.Count -gt 0) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host "Coverage ratchet regressions:"
    foreach ($r in $regressions) { Write-Host ("  " + $r) }
    Write-Fail ("coverage ratchet regression ({0} file(s))" -f $regressions.Count)
  }

  # All-files 99/95 holds only when the exemption list is empty. Per-file
  # floors always run. Report the real all-files number either way.
  if ($exemptMap.Count -eq 0 -and ($lineCov -lt $MinLineCoverage -or $branchCov -lt $MinBranchCoverage)) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host "Files under the coverage floor:"
    foreach ($o in $offenders) { Write-Host ("  " + $o) }
    Write-Fail ("coverage below floor: line {0}/{1} branch {2}/{3}" -f `
      $lineCov, $MinLineCoverage, $branchCov, $MinBranchCoverage)
  }

  if ($offenders.Count -gt 0) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host "Files under the coverage floor:"
    foreach ($o in $offenders) { Write-Host ("  " + $o) }
    Write-Fail ("coverage below floor: line {0}/{1} branch {2}/{3}" -f `
      $lineCov, $MinLineCoverage, $branchCov, $MinBranchCoverage)
  }

  # Brief 07: packing libs have their own floor so a large file cannot hide
  # behind well-covered neighbours.
  foreach ($packFile in @(
    "packing_lib.js",
    "packing_helpers.js",
    "packing_stages.js",
    "packing_attributes.js",
    "packing_climate.js",
    "packing_ncl_stub.js",
    "packing_validate.js",
    "collection_rules.js",
    "after_write_lib.js"
  )) {
    $packLine = $null
    $packBranch = $null
    $packRe = '^#\s*(\S*' + [regex]::Escape($packFile) + ')\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)\s*\|'
    foreach ($row in ($outText -split "`r?`n")) {
      if ($row -match $packRe) {
        $packLine = [double]$Matches[2]
        $packBranch = [double]$Matches[3]
        break
      }
    }
    if ($null -eq $packLine -or $null -eq $packBranch) {
      try { Stop-Process -Id $pbProc.Id -Force } catch {}
      Write-Host $outText
      Write-Fail ("could not parse {0} coverage row (fail closed)" -f $packFile)
    }
    if ($packLine -lt $MinLineCoverage -or $packBranch -lt $MinBranchCoverage) {
      try { Stop-Process -Id $pbProc.Id -Force } catch {}
      Write-Fail ("{0} coverage below floor: line {1}/{2} branch {3}/{4}" -f `
        $packFile, $packLine, $MinLineCoverage, $packBranch, $MinBranchCoverage)
    }
  }

  # Collection rule audit: live rule must match RULES[template] string for string.
  $colPass = 0
  $colTotal = 0
  $openHits = @()
  try {
    # Load RULES from collection_rules.js so this file does not copy the strings.
    $dumpPath = Join-Path $TmpRoot "dump-rules.cjs"
    $rulesOut = Join-Path $TmpRoot "rules-out.txt"
    $rulesErr = Join-Path $TmpRoot "rules-err.txt"
    Set-Content -LiteralPath $dumpPath -Encoding ASCII -Value @(
      'const path = require("path")'
      'const file = path.join(__dirname, "..", "pb", "pb_hooks", "collection_rules.js")'
      'process.stdout.write(JSON.stringify(require(file).RULES))'
    )
    $dumpProc = Start-Process -FilePath "node" `
      -ArgumentList @($dumpPath) `
      -WorkingDirectory $Root `
      -RedirectStandardOutput $rulesOut -RedirectStandardError $rulesErr `
      -PassThru -NoNewWindow -Wait
    if ($dumpProc.ExitCode -ne 0) {
      $dumpText = ""
      if (Test-Path $rulesErr) { $dumpText = Get-Content $rulesErr -Raw }
      throw ("RULES dump failed: " + $dumpText)
    }
    $RULES = (Get-Content $rulesOut -Raw) | ConvertFrom-Json
    if ($null -eq $RULES) { throw "RULES dump parsed to null" }

    $templateOf = @{}
    Get-ChildItem $MigDir -Filter "*.js" | ForEach-Object {
      $text = Get-Content $_.FullName -Raw
      $rx = [regex]'define\(app, users, scopes, "([a-z_]+)", "(T\d)"'
      foreach ($m in $rx.Matches($text)) {
        $templateOf[$m.Groups[1].Value] = $m.Groups[2].Value
      }
    }

    $loginBody = @{ identity = $AdminEmail; password = $AdminPassword } | ConvertTo-Json
    $login = Invoke-RestMethod -Uri "$baseUrl/api/collections/_superusers/auth-with-password" `
      -Method POST -Body $loginBody -ContentType "application/json"
    $headers = @{ Authorization = $login.token }
    $cols = Invoke-RestMethod -Uri "$baseUrl/api/collections?perPage=200" -Headers $headers
    $ruleKeys = @("listRule", "viewRule", "createRule", "updateRule", "deleteRule")
    foreach ($c in $cols.items) {
      if ($c.name -like "_*") { continue }
      if ($c.type -eq "view") { continue }
      $colTotal++
      $hits = @()
      if ($c.name -eq "users" -or $c.name -eq "scopes") {
        foreach ($k in $ruleKeys) {
          if ($c.$k -eq "") { $hits += $k }
        }
      } else {
        $tmpl = $templateOf[$c.name]
        if (-not $tmpl) {
          $hits += "no template"
        } elseif (-not $RULES.$tmpl) {
          $hits += ("missing RULES." + $tmpl)
        } else {
          $want = $RULES.$tmpl
          foreach ($k in $ruleKeys) {
            $expect = $want.$k
            # token_ref is a credential. Stock T3 list/view is member-read.
            if ($c.name -eq "backup_targets" -and ($k -eq "listRule" -or $k -eq "viewRule")) {
              $expect = $want.createRule
            }
            if (-not (Test-SameRule $c.$k $expect)) { $hits += $k }
          }
        }
      }
      if ($hits.Count -gt 0) {
        $openHits += ($c.name + " " + ($hits -join ","))
      } else {
        $colPass++
      }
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
    Write-Fail ("collections with rule drift: {0}/{1} ruled ({2})" -f $colPass, $colTotal, ($openHits -join "; "))
  }

  Write-Host ("PASS  migrations {0}/{0}  collections {1}/{1} ruled  assertions {2}/{2}  coverage line {3} branch {4}" -f `
    $migCount, $colPass, $passAssert, $lineCov, $branchCov)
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
