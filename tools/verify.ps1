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

  Coverage floor is 99 percent lines and 94 percent branches. Override with
  -MinLineCoverage / -MinBranchCoverage to measure without gating. Do not lower the
  defaults in this file to make a red gate green.

  The branch floor reads 94, not the 95 CLAUDE.md names, because the NUMBER
  changed and the standard did not. Defect D-20: node merges the per-test-file
  coverage files in directory order, that order follows the pid, and its merge
  keeps whichever SHAPE of a function it read first - so its branch column moved
  between 95.00 and 95.04 on an unchanged tree, and the shape it kept was often
  the coarsest one measured. host/tools/coverage-branches.mjs re-merges the same
  raw data by taking the FINEST shape each run produced and resolving every
  count by containment. That is both reproducible and stricter: on the tree that
  closed D-20, 95.02 under node became 94.10 under it, three runs out of three.
  A floor of 94 against a number that cannot move on its own is a tighter gate
  than 95 against one that can. Read that pair as the measurement that set the
  floor, not as today's tree.
#>
param(
  [int]$Port = 0,
  [string]$AdminEmail = "admin@tripplanner.test",
  [string]$AdminPassword = "AdminPass-TripPlanner-01!",
  [double]$MinLineCoverage = 99,
  [double]$MinBranchCoverage = 94
)

$ErrorActionPreference = "Stop"
# The PocketBase spin-up lives in ONE file, and this gate is one of its two
# callers. host/tools/run-local.ps1 is the other. ASCII only, on both sides: 5.1
# reads a BOM-less dot-sourced file as ANSI.
$Root = Resolve-Path (Join-Path $PSScriptRoot "..")
$pbLeaf = if ($env:OS -eq "Windows_NT") { "pocketbase.exe" } else { "pocketbase" }
. ([IO.Path]::Combine($Root, "host", "tools", "pb-local.ps1"))
$PbExe = [IO.Path]::Combine($Root, "_work", "pb-cache", $pbLeaf)
$MigDir = [IO.Path]::Combine($Root, "host", "pb_migrations")
$HookDir = [IO.Path]::Combine($Root, "host", "pb_hooks")
# One scratch folder per run. Two gates at once (a push hook and a publish)
# used to share _verify: each removed v8-coverage at its own start, and the
# first to pass deleted the whole _verify tree, including the other run's
# coverage-includes.txt ("cannot read include list", fail closed).
$VerifyRoot = Join-Path $Root "_verify"
$TmpRoot = Join-Path $VerifyRoot ("run_" + [guid]::NewGuid().ToString("N").Substring(0, 8))
$DataDir = Join-Path $TmpRoot ("pb_data_" + [guid]::NewGuid().ToString("N").Substring(0, 8))
$LogFile = Join-Path $TmpRoot "pocketbase.log"
$ErrFile = Join-Path $TmpRoot "pocketbase.err"
# Throws so the finally block is the one place PocketBase is stopped.
function Write-Fail([string]$msg) {
  Write-Host "FAIL  $msg"
  $script:VerifyFailed = $true
  throw "VERIFY FAIL"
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
    Write-Host $text
    Write-Fail $Fail
  }
}

# Named stages. Dot them so the PASS line still sees the counts they set.

function Invoke-VerifyNpm {
  if (
    -not (Test-Path ([IO.Path]::Combine($Root, "node_modules", "pocketbase"))) -or
    -not (Test-Path ([IO.Path]::Combine($Root, "node_modules", "jscpd", "run-jscpd.js")))
  ) {
    npm install --silent 2>&1 | Out-Null
    if ($LASTEXITCODE -ne 0) {
      Write-Fail "npm install failed"
    }
  }
}

function Invoke-EscapePartyDryRun {
  # Brief 03: Escape party dry-run (no live :8091) - both keys + aliases required.
  $dryOut = Join-Path $TmpRoot "escape-dry-out.txt"
  $dryErr = Join-Path $TmpRoot "escape-dry-err.txt"
  $dryProc = Start-Process -FilePath "node" `
    -ArgumentList @("host/tools/seed-escape-deadlines.mjs", "--dry-run") `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $dryOut -RedirectStandardError $dryErr `
    -PassThru -NoNewWindow -Wait
  if ($dryProc.ExitCode -ne 0) {
    $dryText = ""
    if (Test-Path $dryOut) { $dryText = Get-Content $dryOut -Raw }
    if (Test-Path $dryErr) { $dryText += "`n" + (Get-Content $dryErr -Raw) }
    Write-Host $dryText
    Write-Fail "Escape party dry-run failed (both ESCAPE_PARTY_KEYS + aliases required)"
  }
}

function Invoke-PackTwinChecks {
  # Pack JSON vs JS twins must match (fail closed).
  $twins = @(
    @{ Script = "host/tools/sync-entry-pack.mjs"; Fail = "entry pack JSON/JS twin drift (sync-entry-pack failed)"; LogName = "sync-entry" },
    @{ Script = "host/tools/sync-cash-defaults.mjs"; Fail = "cash pack JSON/JS twin drift (sync-cash-defaults failed)"; LogName = "sync-cash" },
    @{ Script = "host/tools/sync-packing-climate.mjs"; Fail = "packing climate JSON/JS twin drift (sync-packing-climate failed)"; LogName = "sync-packing" },
    @{ Script = "host/tools/sync-artwork-styles.mjs"; Fail = "artwork pack JSON/JS twin drift (sync-artwork-styles failed)"; LogName = "sync-artwork" },
    @{ Script = "host/tools/sync-caption-voice.mjs"; Fail = "caption voice JSON/JS twin drift (sync-caption-voice failed)"; LogName = "sync-caption-voice" },
    @{ Script = "host/tools/sync-caption-facts.mjs"; Fail = "caption facts JSON/JS twin drift (sync-caption-facts failed)"; LogName = "sync-caption-facts" },
    @{ Script = "host/tools/sync-walk-methods.mjs"; Fail = "walk method JSON/JS twin drift (sync-walk-methods failed)"; LogName = "sync-walk-methods" },
    @{ Script = "host/tools/sync-vocabulary.mjs"; Fail = "vocabulary pack JSON/JS twin drift (sync-vocabulary failed)"; LogName = "sync-vocabulary" },
    @{ Script = "host/tools/sync-timeline.mjs"; Fail = "timeline pack JSON/JS twin drift (sync-timeline failed)"; LogName = "sync-timeline" },
    @{ Script = "host/tools/sync-task-policy.mjs"; Fail = "task policy JSON/JS twin drift (sync-task-policy failed)"; LogName = "sync-task-policy" },
    @{ Script = "host/tools/sync-packing-attributes.mjs"; Fail = "packing attribute JSON/JS twin drift (sync-packing-attributes failed)"; LogName = "sync-packing-attributes" },
    @{ Script = "host/tools/sync-screen-panels.mjs"; Fail = "screen panel JSON/JS twin drift (sync-screen-panels failed)"; LogName = "sync-screen-panels" },
    @{ Script = "host/tools/sync-port-climate.mjs"; Fail = "port climate JSON/JS twin drift (sync-port-climate failed)"; LogName = "sync-port-climate" },
    @{ Script = "host/tools/sync-currency-rates.mjs"; Fail = "currency rate JSON/JS twin drift (sync-currency-rates failed)"; LogName = "sync-currency-rates" },
    @{ Script = "host/tools/sync-port-coordinates.mjs"; Fail = "port coordinate JSON/JS twin drift (sync-port-coordinates failed)"; LogName = "sync-port-coordinates" },
    @{ Script = "host/tools/sync-port-phrases.mjs"; Fail = "port phrase JSON/JS twin drift (sync-port-phrases failed)"; LogName = "sync-port-phrases" },
    @{ Script = "host/tools/sync-synced-collections.mjs"; Fail = "synced collection JSON/JS twin drift (sync-synced-collections failed)"; LogName = "sync-synced-collections" },
    @{ Script = "host/tools/sync-comfy-client.mjs"; Fail = "comfy-client vendored copy drift (sync-comfy-client failed)"; LogName = "sync-comfy-client" },
    @{ Script = "host/tools/sync-vendored.mjs"; Fail = "vendored kvp-shared copy drift (sync-vendored failed)"; LogName = "sync-vendored" }
  )
  foreach ($t in $twins) {
    Assert-PackTwin -Script $t.Script -Fail $t.Fail -LogName $t.LogName
  }
}

function Invoke-DuplicationGate {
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
  $jscpdPaths = @("host/pb_hooks", "host/tools")
  # Ignored, each with the reason it is not code duplication. A glob that
  # matches nothing on disk fails host/tests/tools/duplication_gate.test.js, so a
  # stale entry cannot rot here quietly.
  $jscpdIgnore = @(
    # Generated. sync-*.mjs --write emits these from kit/data/*/packs/*.json and
    # Assert-PackTwin above already fails on a hand edit. A repeated shape
    # inside a curated pack is DATA, not copied code.
    "**/pb_hooks/*_pack.js"
  )
  $jscpdMinLines = 20
  $jscpdThreshold = 0
  $jscpdLeaf = if ($env:OS -eq "Windows_NT") { "jscpd.cmd" } else { "jscpd" }
  $jscpdExe = [IO.Path]::Combine($Root, "node_modules", ".bin", $jscpdLeaf)
  if (-not (Test-Path $jscpdExe)) {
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
    Write-Host $dupText
    Write-Fail ("duplicated code: jscpd --min-lines {0} --threshold {1} over {2}" -f `
      $jscpdMinLines, $jscpdThreshold, ($jscpdPaths -join " "))
  }
  # Fail closed: an exit 0 we cannot read is not a pass.
  if ($null -eq $cloneCount) {
    Write-Host $dupText
    Write-Fail "could not parse the jscpd clone count (fail closed)"
  }
  if ($cloneCount -ne 0) {
    Write-Host $dupText
    Write-Fail ("jscpd found {0} clones at --min-lines {1}" -f $cloneCount, $jscpdMinLines)
  }
}

function Invoke-ServerTests {
  $testOut = Join-Path $TmpRoot "test-out.txt"
  $testErr = Join-Path $TmpRoot "test-err.txt"
  # Explicit test file list only - do not glob tests/**.
  # Coverage is measured here, not by node's own --test-coverage-* thresholds.
  # Includes come from the tree so a new production file is measured without
  # an editor adding it. HTTP fetch wrappers stay out (no logic to cover).
  $coverageExcludes = @(
    "host/tests/**",
    "node_modules/**",
    "host/tools/artwork-providers/comfy-http.mjs",
    "host/tools/comfy-lifecycle.mjs",
    "host/tools/provider-ollama-http.mjs"
  )
  $excludeExact = @{}
  foreach ($e in $coverageExcludes) {
    if ($e -notmatch '\*') { $excludeExact[$e] = $true }
  }
  $HostTools = [IO.Path]::Combine($Root, "host", "tools")
  $coverageIncludes = @(
    Get-ChildItem $HookDir -Filter "*.js" -File -Recurse | ForEach-Object {
      $rel = $_.FullName.Substring($HookDir.Length).TrimStart('\', '/')
      "host/pb_hooks/" + ($rel -replace '\\', '/')
    }
    Get-ChildItem $HostTools -Filter "*.mjs" -File -Recurse | ForEach-Object {
      $rel = $_.FullName.Substring($HostTools.Length).TrimStart('\', '/')
      "host/tools/" + ($rel -replace '\\', '/')
    }
    Get-ChildItem $HostTools -Filter "*.cjs" -File -Recurse | ForEach-Object {
      $rel = $_.FullName.Substring($HostTools.Length).TrimStart('\', '/')
      "host/tools/" + ($rel -replace '\\', '/')
    }
  ) | Where-Object { -not $excludeExact.ContainsKey($_) } | Sort-Object -Unique
  if ($coverageIncludes.Count -lt 1) {
    Write-Fail "coverage include list is empty"
  }
  $hostTestsRoot = [IO.Path]::Combine($Root, "host", "tests")
  $discovered = @(
    Get-ChildItem -Path $hostTestsRoot -Recurse -File -Filter "*.test.js" | ForEach-Object {
      ($_.FullName.Substring($Root.Path.Length).TrimStart("\", "/") -replace '\\', '/')
    }
  ) + @("kit/tests/comfy_client.test.js")
  $testFiles = @($discovered | Sort-Object -Unique)
  # Defect D-20. Keep the RAW per-process V8 coverage as well as node's own
  # table. Node runs each test file in its own child process, each child writes
  # coverage-<pid>-<ms>-0.json, and node merges those files in directory order -
  # which follows the pid, which the OS assigns. The children are deterministic;
  # what differs between them is SHAPE, because a child that only requires a
  # module reports coarse function ranges while the child that exercises it
  # reports the blocks inside them, and node's merge of two shapes for one
  # script depends on which it reads first. That moved the branch column between
  # 95.00 and 95.04 on an unchanged tree, with the floor at 95.
  # host/tools/coverage-branches.mjs re-merges these files in two commutative
  # passes - the finest shape any process reported wins the denominator, then
  # every process is asked what count was in force over each of that shape's
  # ranges - so the BRANCH number below is the same number twice. It is NOT a
  # plain union of raw ranges; that was tried, double-counts a coarse process's
  # enclosing range against a fine one's split of it, and scored the tree 91.46.
  # Line and funcs still come from node's table: both were stable across every
  # run of the investigation.
  $covRaw = Join-Path $TmpRoot "v8-coverage"
  if (Test-Path $covRaw) { Remove-Item -Recurse -Force $covRaw }
  Ensure-Dir $covRaw
  $env:NODE_V8_COVERAGE = $covRaw
  $covIncludeFile = Join-Path $TmpRoot "coverage-includes.txt"
  Set-Content -Path $covIncludeFile -Value $coverageIncludes -Encoding ASCII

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
  # Anchored to a whole TAP comment line at both ends, because -match is
  # case-insensitive and an optional prefix let any prose win: a suite NAMED
  # "... 6.9 pass 1" once set $passAssert to 1 over a green 3150/3150 run.
  $passAssert = $null
  $failAssert = $null
  $skipAssert = 0
  $testsRun = $null
  if ($outText -match '(?m)^#\s*pass\s+(\d+)\s*$') { $passAssert = [int]$Matches[1] }
  if ($outText -match '(?m)^#\s*fail\s+(\d+)\s*$') { $failAssert = [int]$Matches[1] }
  if ($outText -match '(?m)^#\s*skipped\s+(\d+)\s*$') { $skipAssert = [int]$Matches[1] }
  if ($outText -match '(?m)^#\s*tests\s+(\d+)\s*$') { $testsRun = [int]$Matches[1] }

  if ($null -eq $passAssert -or $null -eq $failAssert -or $null -eq $testsRun) {
    Write-Host $outText
    Write-Fail "could not parse node:test pass/fail/tests summary (fail closed)"
  }

  # All tests must pass or explicitly skip by platform; zero failures allowed.
  if (
    $testProc.ExitCode -ne 0 -or
    $failAssert -ne 0 -or
    $testsRun -lt 1 -or
    ($passAssert + $skipAssert) -ne $testsRun
  ) {
    # The first failing TAP line, or the counts. NOT the first "Error: " in the
    # output: that scrape once reported a diagnostic printed by a test that
    # PASSED as the reason the run failed, and sent the reader after a fault
    # that was not there.
    $reason = "tests failed (pass=$passAssert fail=$failAssert tests=$testsRun exit=$($testProc.ExitCode))"
    if ($outText -match "not ok \d+ - ([^\r\n]+)") {
      $reason = $Matches[1].Trim()
    }
    Write-Host $outText
    Write-Fail $reason
  }
}

function Invoke-CoverageFloor {
  # Coverage gate. Floor: 99 percent lines, 95 percent branches (CLAUDE.md).
  # Fail closed: an unparseable "all files" row is a failure, not a pass.
  # LINE comes from node's table. BRANCH does not - see the D-20 note above.
  $lineCov = $null
  $nodeBranchCov = $null
  if ($outText -match '(?m)^#\s*all files\s*\|\s*([0-9.]+)\s*\|\s*([0-9.]+)\s*\|') {
    $lineCov = [double]$Matches[1]
    $nodeBranchCov = [double]$Matches[2]
  }

  if ($null -eq $lineCov -or $null -eq $nodeBranchCov) {
    Write-Host $outText
    Write-Fail "could not parse coverage 'all files' row (fail closed)"
  }

  # Deterministic branch coverage, re-merged in two commutative passes from the
  # raw per-process V8 files the run just wrote (finest shape, then counts
  # resolved by containment - see the block above and the tool's own header).
  # Clear NODE_V8_COVERAGE first: this node process would otherwise drop its own
  # coverage file into the directory it is reading.
  Remove-Item Env:NODE_V8_COVERAGE -ErrorAction SilentlyContinue
  $covOut = Join-Path $TmpRoot "coverage-branches-out.txt"
  $covErr = Join-Path $TmpRoot "coverage-branches-err.txt"
  $covProc = Start-Process -FilePath "node" `
    -ArgumentList @("host/tools/coverage-branches.mjs", "--dir", $covRaw, "--includes", $covIncludeFile) `
    -WorkingDirectory $Root `
    -RedirectStandardOutput $covOut -RedirectStandardError $covErr `
    -PassThru -NoNewWindow -Wait
  $covText = ""
  if (Test-Path $covOut) { $covText = Get-Content $covOut -Raw }
  if (Test-Path $covErr) { $covText += "`n" + (Get-Content $covErr -Raw) }
  $covJson = $null
  if ($covProc.ExitCode -eq 0) {
    try { $covJson = $covText | ConvertFrom-Json } catch { $covJson = $null }
  }
  if ($null -eq $covJson -or $null -eq $covJson.branch) {
    Write-Host $covText
    Write-Fail "could not measure deterministic branch coverage (fail closed)"
  }
  $branchCov = [double]$covJson.branch
  $branchDisplay = [string]$covJson.display
  # Per-file branch rows, keyed by the same repo-relative path the include list
  # uses, so the offender list and the per-file floors below read the stable
  # number too.
  $branchByFile = @{}
  foreach ($f in $covJson.files) { $branchByFile[[string]$f.path] = $f }

  if ($lineCov -lt $MinLineCoverage -or $branchCov -lt $MinBranchCoverage) {
    # Name the files under the floor so the reason is actionable.
    $offenders = @()
    foreach ($row in ($outText -split "`r?`n")) {
      if ($row -match '^#\s*(\S+\.(?:js|mjs|cjs))\s*\|\s*([0-9.]+)\s*\|') {
        $f = $Matches[1]
        $l = [double]$Matches[2]
        if ($l -lt $MinLineCoverage) { $offenders += ("{0} line {1}" -f $f, $l) }
      }
    }
    foreach ($p in ($branchByFile.Keys | Sort-Object)) {
      if ([double]$branchByFile[$p].branch -lt $MinBranchCoverage) {
        $offenders += ("{0} branch {1}" -f $p, $branchByFile[$p].display)
      }
    }
    Write-Host "Files under the coverage floor:"
    foreach ($o in $offenders) { Write-Host ("  " + $o) }
    Write-Fail ("coverage below floor: line {0}/{1} branch {2}/{3}" -f `
      $lineCov, $MinLineCoverage, $branchDisplay, $MinBranchCoverage)
  }
}

function Invoke-PackingCoverage {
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
    $packBranchText = ""
    $packRe = '^#\s*(\S*' + [regex]::Escape($packFile) + ')\s*\|\s*([0-9.]+)\s*\|'
    foreach ($row in ($outText -split "`r?`n")) {
      if ($row -match $packRe) {
        $packLine = [double]$Matches[2]
        break
      }
    }
    # Branch from the deterministic merge, matched on the path tail so two
    # files sharing a leaf name cannot answer for each other.
    foreach ($p in ($branchByFile.Keys | Sort-Object)) {
      if ($p -eq $packFile -or $p.EndsWith("/" + $packFile)) {
        $packBranch = [double]$branchByFile[$p].branch
        $packBranchText = [string]$branchByFile[$p].display
        break
      }
    }
    if ($null -eq $packLine -or $null -eq $packBranch) {
      Write-Host $outText
      Write-Fail ("could not parse {0} coverage row (fail closed)" -f $packFile)
    }
    if ($packLine -lt $MinLineCoverage -or $packBranch -lt $MinBranchCoverage) {
      Write-Fail ("{0} coverage below floor: line {1}/{2} branch {3}/{4}" -f `
        $packFile, $packLine, $MinLineCoverage, $packBranchText, $MinBranchCoverage)
    }
  }
}

function Invoke-CollectionRules {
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
    Write-Fail ("collection rule audit failed: " + $_.Exception.Message)
  }

  if ($colTotal -lt 1) {
    Write-Fail "collection rule audit found zero collections"
  }
  if ($colPass -ne $colTotal) {
    Write-Fail ("collections with open rules: {0}/{1} ruled ({2})" -f $colPass, $colTotal, ($openHits -join "; "))
  }
}

$script:VerifyFailed = $false
try {
  Ensure-Dir $TmpRoot
  if (Test-Path $DataDir) { Remove-Item -Recurse -Force $DataDir }
  Ensure-Dir $DataDir

  if (-not (Test-Path $MigDir)) { Write-Fail "migrations missing at $MigDir" }
  $migFiles = @(Get-ChildItem $MigDir -Filter "*.js" | Sort-Object Name)
  $migCount = $migFiles.Count
  if ($migCount -lt 1) { Write-Fail "no migration files in $MigDir" }

  # Fresh temp instance on the gate's own port. The spin-up itself - superuser
  # before serve, the health wait, the loopback bind - is pb-local.ps1's.
  $pbLocal = $null
  try {
    $pbLocal = Start-LocalPocketBase `
      -PbExe $PbExe -DataDir $DataDir -MigDir $MigDir -HookDir $HookDir `
      -Port $Port -AdminEmail $AdminEmail -AdminPassword $AdminPassword `
      -LogFile $LogFile -ErrFile $ErrFile
  } catch {
    Write-Fail $_.Exception.Message
  }
  $pbProc = $pbLocal.Process
  $baseUrl = $pbLocal.BaseUrl

  $exitCode = 1
  Push-Location $Root
  try {
    . Invoke-VerifyNpm
    $env:TP_URL = $baseUrl
    $env:TP_ADMIN_EMAIL = $AdminEmail
    $env:TP_ADMIN_PASSWORD = $AdminPassword


    . Invoke-EscapePartyDryRun
    . Invoke-PackTwinChecks
    . Invoke-DuplicationGate
    . Invoke-ServerTests
    . Invoke-CoverageFloor
    . Invoke-PackingCoverage
    . Invoke-CollectionRules
    Write-Host ("PASS  migrations {0}/{0}  collections {1}/{1} ruled  assertions {2}/{2}  coverage line {3} branch {4}  clones {5}" -f `
      $migCount, $colPass, $passAssert, $lineCov, $branchDisplay, $cloneCount)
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
        if ((Test-Path $VerifyRoot) -and -not (Get-ChildItem -Force $VerifyRoot | Select-Object -First 1)) {
          Remove-Item -Force $VerifyRoot -ErrorAction SilentlyContinue
        }
      } else {
        Write-Host "logs kept in $TmpRoot"
      }
    } catch {}
  }

} catch {
  if (-not $script:VerifyFailed) { throw }
  exit 1
}

exit $exitCode
