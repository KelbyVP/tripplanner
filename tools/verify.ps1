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
  if (
    -not (Test-Path (Join-Path $Root "node_modules\pocketbase")) -or
    -not (Test-Path (Join-Path $Root "node_modules\.bin\jscpd.cmd"))
  ) {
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
    @{ Script = "tools/sync-walk-methods.mjs"; Fail = "walk method JSON/JS twin drift (sync-walk-methods failed)"; LogName = "sync-walk-methods" },
    @{ Script = "tools/sync-comfy-client.mjs"; Fail = "comfy-client vendored copy drift (sync-comfy-client failed)"; LogName = "sync-comfy-client" }
  )
  foreach ($t in $twins) {
    Assert-PackTwin -Script $t.Script -Fail $t.Fail -LogName $t.LogName
  }

  # ---------------------------------------------------------------------------
  # Duplication gate. Definition-of-done item 9.
  #
  # tests/tools/twin_parity.test.js compares EXPORT NAMES between the artwork
  # and caption twins, so a copy hidden behind a rename - parseWorkerFlags
  # against parseCaptionWorkerFlags - never enters the name intersection and
  # parity cannot see it. jscpd reads bodies, which is that blind spot exactly.
  #
  # Scope is the server source this gate owns. client/ belongs to
  # client/tools/verify-ui.ps1, which is a separate gate on purpose. tests/ is
  # out because the artwork and caption suites are deliberately parallel: each
  # twin needs its own coverage, and a shared test body would prove one side.
  $jscpdPaths = @("pb/pb_hooks", "tools")
  # Ignored, each with the reason it is not code duplication. A glob that
  # matches nothing on disk fails tests/tools/duplication_gate.test.js, so a
  # stale entry cannot rot here quietly.
  $jscpdIgnore = @(
    # Generated. sync-*.mjs --write emits these from data/*/packs/*.json and
    # Assert-PackTwin above already fails on a hand edit. A repeated shape
    # inside a curated pack is DATA, not copied code.
    "**/pb_hooks/*_pack.js",
    # Vendored. tools/sync-comfy-client.mjs keeps this byte-identical to its
    # upstream on purpose, so it is not ours to de-duplicate.
    "**/tools/vendor/**"
  )
  $jscpdMinLines = 20
  $jscpdThreshold = 0
  $jscpdExe = Join-Path $Root "node_modules\.bin\jscpd.cmd"
  if (-not (Test-Path $jscpdExe)) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Fail "jscpd missing at $jscpdExe - run npm install (it is a devDependency)"
  }
  $dupOut = Join-Path $TmpRoot "jscpd-out.txt"
  $dupErr = Join-Path $TmpRoot "jscpd-err.txt"
  $dupArgs = @(
    "--min-lines", "$jscpdMinLines",
    "--threshold", "$jscpdThreshold",
    "--reporters", "console",
    "--no-colors",
    "--no-tips",
    "--ignore", ($jscpdIgnore -join ",")
  ) + $jscpdPaths
  $dupProc = Start-Process -FilePath $jscpdExe `
    -ArgumentList $dupArgs `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $dupOut -RedirectStandardError $dupErr `
    -PassThru -NoNewWindow -Wait
  $dupText = ""
  if (Test-Path $dupOut) { $dupText = Get-Content $dupOut -Raw }
  if (Test-Path $dupErr) { $dupText += "`n" + (Get-Content $dupErr -Raw) }
  $cloneCount = $null
  if ($dupText -match '(?m)^Found\s+(\d+)\s+clones\.') { $cloneCount = [int]$Matches[1] }
  if ($dupProc.ExitCode -ne 0) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $dupText
    Write-Fail ("duplicated code: jscpd --min-lines {0} --threshold {1} over {2}" -f `
      $jscpdMinLines, $jscpdThreshold, ($jscpdPaths -join " "))
  }
  # Fail closed: an exit 0 we cannot read is not a pass.
  if ($null -eq $cloneCount) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $dupText
    Write-Fail "could not parse the jscpd clone count (fail closed)"
  }
  if ($cloneCount -ne 0) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Host $dupText
    Write-Fail ("jscpd found {0} clones at --min-lines {1}" -f $cloneCount, $jscpdMinLines)
  }

  $testOut = Join-Path $TmpRoot "test-out.txt"
  $testErr = Join-Path $TmpRoot "test-err.txt"
  # Explicit test file list only - do not glob tests/**.
  # Coverage is measured here, not by node's own --test-coverage-* thresholds.
  # Includes come from the tree so a new production file is measured without
  # an editor adding it. HTTP fetch wrappers stay out (no logic to cover).
  $coverageExcludes = @(
    "tests/**",
    "node_modules/**",
    "tools/artwork-providers/comfy-http.mjs",
    "tools/comfy-lifecycle.mjs",
    "tools/provider-ollama-http.mjs"
  )
  $excludeExact = @{}
  foreach ($e in $coverageExcludes) {
    if ($e -notmatch '\*') { $excludeExact[$e] = $true }
  }
  $coverageIncludes = @(
    Get-ChildItem $HookDir -Filter "*.js" -File -Recurse | ForEach-Object {
      $rel = $_.FullName.Substring($HookDir.Length).TrimStart('\')
      "pb/pb_hooks/" + ($rel -replace '\\', '/')
    }
    Get-ChildItem $PSScriptRoot -Filter "*.mjs" -File -Recurse | ForEach-Object {
      $rel = $_.FullName.Substring($PSScriptRoot.Length).TrimStart('\')
      "tools/" + ($rel -replace '\\', '/')
    }
    Get-ChildItem $PSScriptRoot -Filter "*.cjs" -File -Recurse | ForEach-Object {
      $rel = $_.FullName.Substring($PSScriptRoot.Length).TrimStart('\')
      "tools/" + ($rel -replace '\\', '/')
    }
  ) | Where-Object { -not $excludeExact.ContainsKey($_) } | Sort-Object -Unique
  if ($coverageIncludes.Count -lt 1) {
    try { Stop-Process -Id $pbProc.Id -Force } catch {}
    Write-Fail "coverage include list is empty"
  }
  $testFiles = @(
    "tests/support/support.test.js",
    "tests/access/scope_lib.test.js",
    "tests/access/isolation.test.js",
    "tests/access/collection_rules.test.js",
    "tests/access/after_write.test.js",
    "tests/access/pack_twin.test.js",
    "tests/access/scope_kernel_model_hook.test.js",
    "tests/access/kernel_single_run.test.js",
    "tests/access/dispatch_split.test.js",
    "tests/reminders/evaluate.test.js",
    "tests/reminders/eval_wired_io.test.js",
    "tests/reminders/util_cutover.test.js",
    "tests/reminders/pr3_wire.test.js",
    "tests/reminders/task_status_model_hook.test.js",
    "tests/reminders/integration.test.js",
    "tests/entry/entry_rules.test.js",
    "tests/entry/lib_gaps.test.js",
    "tests/entry/seed_bundle.test.js",
    "tests/cash/cash_planner.test.js",
    "tests/cash/planner_gaps.test.js",
    "tests/cash/integration.test.js",
    "tests/timeline/timeline.test.js",
    "tests/timeline/lib_gaps.test.js",
    "tests/timeline/ship_time_offset.test.js",
    "tests/packing/covers_branches.test.js",
    "tests/packing/climate.test.js",
    "tests/packing/formality.test.js",
    "tests/packing/recommend_toy.test.js",
    "tests/packing/recommend_input.test.js",
    "tests/packing/recommend_stages_cd.test.js",
    "tests/packing/recommend_stages_ef.test.js",
    "tests/packing/recommend_stages_ghi.test.js",
    "tests/packing/merge.test.js",
    "tests/packing/prompts.test.js",
    "tests/packing/validate.test.js",
    "tests/packing/integration.test.js",
    "tests/packing/seed_tasks.test.js",
    "tests/packing/sync_twin.test.js",
    "tests/artwork/coverage_gaps.test.js",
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
    "tests/artwork/enqueue_fail_closed.test.js",
    "tests/artwork/seed_client.test.js",
    "tests/caption/coverage_gaps.test.js",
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
    "tests/shared/comfy_client.test.js",
    "tests/tools/coverage_gaps.test.js",
    "tests/tools/generated_code.test.js",
    "tests/tools/deliver_notices.test.js",
    "tests/tools/coverage_includes.test.js",
    "tests/tools/content_manifest.test.js",
    "tests/tools/verify_prod.test.js",
    "tests/tools/restore_rehearsal.test.js",
    "tests/caption/export_republish.test.js",
    "tests/tools/legacy_tiebreak.test.js",
    "tests/tools/asset_shared.test.js",
    "tests/tools/twin_parity.test.js",
    "tests/tools/ops_file_list.test.js",
    "tests/tools/test_list.test.js",
    "tests/tools/duplication_gate.test.js",
    "tests/tools/provider_registry.test.js",
    "tests/schema/comparator_fields.test.js",
    "tests/pipeline/contract.test.js",
    "tests/pipeline/resolve.test.js",
    "tests/pipeline/load.test.js",
    "tests/pipeline/coalesce.test.js",
    "tests/pipeline/enqueue_engine.test.js",
    "tests/pipeline/caption_engine.test.js",
    "tests/walk/contract.test.js",
    "tests/walk/catalog.test.js",
    "tests/walk/method_pack.test.js",
    "tests/walk/lib.test.js",
    "tests/walk/preview.test.js",
    "tests/walk/enqueue.test.js",
    "tests/walk/after_write.test.js",
    "tests/walk/request.test.js",
    "tests/walk/worker_queue.test.js",
    "tests/walk/worker_lease.test.js",
    "tests/walk/review.test.js",
    "tests/walk/provider.test.js",
    "tests/walk/provider_ollama.test.js",
    "tests/walk/export.test.js",
    "tests/occasions/display_fields.test.js",
    "tests/ashore/lib.test.js",
    "tests/ashore/hooks.test.js",
    "tests/timeline/ashore_drafts.test.js"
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

  if ($lineCov -lt $MinLineCoverage -or $branchCov -lt $MinBranchCoverage) {
    # Name the files under the floor so the reason is actionable.
    $offenders = @()
    foreach ($row in ($outText -split "`r?`n")) {
      if ($row -match '^#\s*(\S+\.(?:js|mjs|cjs))\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)\s*\|') {
        $f = $Matches[1]
        $l = [double]$Matches[2]
        $b = [double]$Matches[3]
        if ($l -lt $MinLineCoverage -or $b -lt $MinBranchCoverage) {
          $offenders += ("{0} line {1} branch {2}" -f $f, $l, $b)
        }
      }
    }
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

  # Collection rule audit (must succeed).
  $colPass = 0
  $colTotal = 0
  $openHits = @()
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
      $emptyRules = @()
      if ($c.listRule -eq "") { $emptyRules += "listRule" }
      if ($c.viewRule -eq "") { $emptyRules += "viewRule" }
      if ($c.createRule -eq "") { $emptyRules += "createRule" }
      if ($c.updateRule -eq "") { $emptyRules += "updateRule" }
      if ($c.deleteRule -eq "") { $emptyRules += "deleteRule" }
      if ($emptyRules.Count -gt 0) {
        $openHits += ($c.name + " " + ($emptyRules -join ","))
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
    Write-Fail ("collections with open rules: {0}/{1} ruled ({2})" -f $colPass, $colTotal, ($openHits -join "; "))
  }

  Write-Host ("PASS  migrations {0}/{0}  collections {1}/{1} ruled  assertions {2}/{2}  coverage line {3} branch {4}  clones {5}" -f `
    $migCount, $colPass, $passAssert, $lineCov, $branchCov, $cloneCount)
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
