# Brief 06 client verify - separate from server tools\verify.ps1
#
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a UTF-8
# em dash decodes to a curly quote that terminates a string early and breaks
# parsing. Do not put non-ASCII characters in this file.
#
# Coverage floor is 99 percent lines (CLAUDE.md). Override with -MinLineCoverage
# to measure without gating. Do not lower the default in this file to make a red
# gate green. MSVC and OpenCppCoverage report line coverage only. There is no
# branch number for this client, so this gate enforces lines only.
param(
    [string]$QtPrefix = "C:\Qt\6.11.1\msvc2022_64",
    [string]$Config = "Release",
    [string]$TestConfig = "Debug",
    [double]$MinLineCoverage = 99,
    [double]$MinBranchCoverage = 0,
    [string]$CTestExe = "C:\Program Files\CMake\bin\ctest.exe",
    [string]$CoverageExe = ""
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$ClientRoot = Join-Path $RepoRoot "client"
$ClientTools = Join-Path $ClientRoot "tools"
Set-Location $RepoRoot

# 0) Pin PSModulePath to this edition before anything else runs.
# PSModulePath is inherited, and a PowerShell 7 parent prepends its own module
# directories to it. Windows PowerShell 5.1 then auto-loads the 7.x
# Microsoft.PowerShell.Utility manifest rather than its own, and Get-FileHash
# ceases to exist - which is how this gate came to die at the artwork manifest
# sha256 check with "The term 'Get-FileHash' is not recognized". Same class as
# the Qt runtime pin in step 5c: ambient environment choosing a dependency
# build. See module-path-pin.ps1. Every child powershell.exe below inherits the
# pinned value.
. (Join-Path $ClientTools "module-path-pin.ps1")
Set-TpModulePathPin

# Fail closed on the pin itself. Without this, a broken pin surfaces hundreds of
# lines later as a missing tool instead of as the module-path fault it is.
$requiredCmdlets = @("Get-FileHash", "Select-String", "ConvertFrom-Json", "Get-Content", "Set-Content")
$missingCmdlets = @()
foreach ($c in $requiredCmdlets) {
    if (-not (Get-Command $c -ErrorAction SilentlyContinue)) { $missingCmdlets += $c }
}
if ($missingCmdlets.Count -gt 0) {
    Write-Host "FAIL module-path"
    Write-Host ("  cmdlets missing after the pin: " + ($missingCmdlets -join ", "))
    Write-Host ("  PSHOME:        " + $PSHOME)
    Write-Host ("  PSModulePath:  " + $env:PSModulePath)
    exit 1
}

# Every temp file this script makes is listed here and removed on every exit path.
$script:TempFiles = @()
function Remove-TempFiles {
    foreach ($f in $script:TempFiles) {
        if ($f -and (Test-Path $f)) { Remove-Item -Force $f -ErrorAction SilentlyContinue }
    }
}
function Write-Fail([string]$msg) {
    Write-Host "FAIL $msg"
    Remove-TempFiles
    exit 1
}

# Every native command this gate runs goes through this. Defect D-17.
#
# $ErrorActionPreference is "Stop" above, and Windows PowerShell 5.1 turns a
# native command's stderr into an ErrorRecord whenever the enclosing pipeline
# redirects a stream. `verify-ui.ps1 *>&1 | Tee-Object` and
# `$out = & verify-ui.ps1 2>&1` are how every logged run of this gate is
# invoked, so under "Stop" the first stderr line out of cmake, of python, or of
# a child powershell.exe is a TERMINATING error. The gate then dies mid-step
# with no FAIL line at all. cmake writes ordinary warnings to stderr, so the
# run ended inside the configure step and read exactly like a build failure the
# tree never had - a gate accusing the code of its own fault.
#
# Four steps used to save and restore the preference by hand, each carrying its
# own copy of that reason, and eleven other native calls carried nothing. One
# helper owns it now, and host/tests/tools/verify_ui_native_calls.test.js fails
# the server gate if a native call is written outside it, or if a second
# save-and-restore appears.
#
# The engine sets $LASTEXITCODE in the global scope, so it survives the call
# and every step below still reads it exactly as it did before.
#
# The save-and-restore below is deliberately belt AND braces, and a mutation run
# says so: deleting the restore changes nothing, because a bare assignment
# writes a FUNCTION-scoped variable that PowerShell unwinds on return anyway.
# It is here for the next edit, not for this one - anyone who reaches for
# $script: or $global: (which is what a person tries first when the scoping
# surprises them) would otherwise leave the whole rest of the gate running
# under "Continue", and a gate that stops failing closed is worse than the
# defect this helper fixes. The test pins the PROPERTY - the preference is
# "Stop" again on return, throw or no throw - not the implementation, and it
# does go red on a $script: relax with no restore.
function Invoke-Native([scriptblock]$Body) {
    $prev = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try { & $Body } finally { $ErrorActionPreference = $prev }
}

Write-Host "TripPlanner client verify-ui (Briefs 06, 08, 09, and 10)"
Write-Host "Qt kit: $QtPrefix"

# C++ duplication gate. jscpd reads bodies, so a copy behind a rename still
# fails. Scope is the C++ this gate owns: kit, client, features, app, and the
# host channel sources at the top of host/. The server gate keeps its own
# jscpd paths (host/pb_hooks and host/tools) and this step does not change them.
# kit/vendor is third-party source this repository does not author. A repeated
# shape there is the upstream project, not a copy introduced here.
$cppDupMinLines = 20
$cppDupThreshold = 0
$cppDupIgnore = @(
    # Vendored. sync and the drift gate already own kit/vendor. A repeated
    # shape inside an upstream tree is data this repository did not write.
    "**/kit/vendor/**"
)
$cppDupPaths = @("kit", "client", "features", "app")
$hostCpp = Get-ChildItem -Path (Join-Path $RepoRoot "host") -File |
    Where-Object { $_.Extension -in @(".h", ".cpp") }
foreach ($f in $hostCpp) { $cppDupPaths += ("host/" + $f.Name) }
$cppDupExe = Join-Path $RepoRoot "node_modules\.bin\jscpd.cmd"
if (-not (Test-Path $cppDupExe)) {
    Write-Fail "jscpd missing at $cppDupExe - run npm install (it is a devDependency)"
}
$cppDupOut = Join-Path $env:TEMP "tp-verify-ui-jscpd-out.txt"
$cppDupErr = Join-Path $env:TEMP "tp-verify-ui-jscpd-err.txt"
$script:TempFiles += @($cppDupOut, $cppDupErr)
$cppDupArgs = @(
    "--format", "cpp",
    "--min-lines", "$cppDupMinLines",
    "--threshold", "$cppDupThreshold",
    "--reporters", "console",
    "--no-colors",
    "--no-tips",
    "--ignore", ($cppDupIgnore -join ","),
    "--pattern", "**/*.{h,hpp,cpp,cc,cxx}"
) + $cppDupPaths
$cppDupProc = Start-Process -FilePath $cppDupExe `
    -ArgumentList $cppDupArgs `
    -WorkingDirectory $RepoRoot `
    -RedirectStandardOutput $cppDupOut -RedirectStandardError $cppDupErr `
    -PassThru -NoNewWindow -Wait
$cppDupText = ""
if (Test-Path $cppDupOut) { $cppDupText = Get-Content $cppDupOut -Raw }
if (Test-Path $cppDupErr) { $cppDupText += "`n" + (Get-Content $cppDupErr -Raw) }
$cppDupClones = $null
if ($cppDupText -match '(?m)^Found\s+(\d+)\s+clones\.') { $cppDupClones = [int]$Matches[1] }
if ($cppDupProc.ExitCode -ne 0) {
    Write-Host $cppDupText
    Write-Fail ("duplicated C++: jscpd --format cpp --min-lines {0} --threshold {1}" -f `
        $cppDupMinLines, $cppDupThreshold)
}
if ($null -eq $cppDupClones) {
    Write-Host $cppDupText
    Write-Fail "could not parse the C++ jscpd clone count (fail closed)"
}
if ($cppDupClones -ne 0) {
    Write-Host $cppDupText
    Write-Fail ("jscpd found {0} C++ clones at --min-lines {1}" -f $cppDupClones, $cppDupMinLines)
}

. (Join-Path $PSScriptRoot "gates\ui-static.ps1")
# 2) Fixture labeling
#
# Brief 10 PR 5: artwork and caption keys no longer come from this JSON when the
# repository serves live or last-good rows. TodayViewModel keys both channels
# off ITripRepository visibleDay() and days(), so this fixture is the miss path
# only - idle process, empty last-good, or a projection that cannot form a date
# (K5, K7). The label below still gates the fixture because that miss path is
# what look-lock and every idle test still paint.
#
# TDD step 4.6: the directory holds more than one trip shape now, so this sweeps
# every file in it. Gating escape_day6.json by name left a second fixture free
# to arrive carrying a real sync payload, which is exactly what the label is
# here to refuse.
$fixtureFiles = @(Get-ChildItem (Join-Path $ClientRoot "fixtures") -Filter "*.json" -File)
if ($fixtureFiles.Count -lt 2) {
    Write-Fail ("client/fixtures/ holds " + $fixtureFiles.Count + " file(s); step 4.6 needs more than one trip shape")
}
$fixtureText = @{}
foreach ($file in $fixtureFiles) {
    $raw = Get-Content $file.FullName -Raw
    if ($raw -notmatch "design fixture - not sync") {
        Write-Fail ("fixture label: " + $file.Name)
    }
    $fixtureText[$file.Name] = $raw
}
if (-not $fixtureText.ContainsKey("escape_day6.json")) {
    Write-Fail "escape_day6.json is missing"
}
Write-Host ("PASS fixture-label " + $fixtureFiles.Count + " file(s)")

# Ticket 20. The 16 device panel sizes live in kit/data/screen_panels.
# Pasting the table back into MetadataScreenRule.cpp restores the copy this
# pack exists to remove. The caption model and uniqueness numbers live in
# the caption voice pack; a client source that hard-codes them is a second home.
$screenRule = Join-Path $ClientRoot "screening\MetadataScreenRule.cpp"
$screenText = Get-Content $screenRule -Raw
if ($screenText -match "750,\s*1334") {
    Write-Fail "MetadataScreenRule.cpp still embeds the device panel table"
}
$panelPack = Join-Path $RepoRoot "kit\data\screen_panels\packs\2026.09.1.json"
if (-not (Test-Path $panelPack)) { Write-Fail "missing screen_panels pack" }
$clientSources = Get-ChildItem $ClientRoot -Recurse -Include *.cpp,*.h,*.qml -File
foreach ($src in $clientSources) {
    $text = Get-Content $src.FullName -Raw
    if ($text -match "max_tokens:\s*24" -or $text -match "word_jaccard_max") {
        Write-Fail ("caption pack constant in client source: " + $src.FullName)
    }
}
Write-Host "PASS pack-reader constants live in the packs"

# 2b) Artwork manifest: every fixture artworkKey resolves, every entry
# file exists, every sha256 matches. Orphans in assets/artwork fail.
$manifestPath = Join-Path $ClientRoot "assets\artwork\artwork_manifest.json"
$artDir = Join-Path $ClientRoot "assets\artwork"
if (-not (Test-Path $manifestPath)) { Write-Fail "missing artwork_manifest.json" }
$manifest = Get-Content $manifestPath -Raw | ConvertFrom-Json
if (-not $manifest.entries) { Write-Fail "artwork manifest has no entries" }
# Every fixture, not only the cruise one: an artworkKey in a second fixture that
# resolves to nothing paints an empty hero with no error, and a memories key in
# a second fixture is the same leak the cruise one is checked for.
$keys = @()
foreach ($name in $fixtureText.Keys) {
    $fxObj = $fixtureText[$name] | ConvertFrom-Json
    if ($fxObj.PSObject.Properties.Name -contains "memories") {
        Write-Fail ("fixture must not carry a memories key: " + $name)
    }
    if ($fxObj.artworkKey) { $keys += $fxObj.artworkKey }
    if ($fxObj.days) {
        foreach ($day in @($fxObj.days)) {
            if ($day.artworkKey) { $keys += $day.artworkKey }
        }
    }
}
foreach ($k in $keys) {
    $entry = $manifest.entries.$k
    if (-not $entry) { Write-Fail "artworkKey $k has no manifest entry" }
    $artFile = Join-Path $artDir $entry.file
    if (-not (Test-Path $artFile)) { Write-Fail "manifest file missing: $($entry.file)" }
    $hash = (Get-FileHash -Algorithm SHA256 -Path $artFile).Hash.ToLowerInvariant()
    if ($hash -ne ([string]$entry.sha256).ToLowerInvariant()) {
        Write-Fail "sha256 mismatch for $($entry.file)"
    }
}
foreach ($name in $manifest.entries.PSObject.Properties.Name) {
    $entry = $manifest.entries.$name
    $artFile = Join-Path $artDir $entry.file
    if (-not (Test-Path $artFile)) { Write-Fail "manifest entry $name names missing file" }
    $hash = (Get-FileHash -Algorithm SHA256 -Path $artFile).Hash.ToLowerInvariant()
    if ($hash -ne ([string]$entry.sha256).ToLowerInvariant()) {
        Write-Fail "sha256 mismatch for $($entry.file)"
    }
}
Write-Host "PASS manifest"

$artworkNames = @("artwork_manifest.json")
foreach ($name in $manifest.entries.PSObject.Properties.Name) {
    $artworkNames += $manifest.entries.$name.file
}
Get-ChildItem $artDir -File | ForEach-Object {
    if ($artworkNames -notcontains $_.Name) {
        Write-Fail ("artwork orphan: " + $_.Name)
    }
}
Write-Host "PASS artwork-orphans"

$cmakePath = Join-Path $RepoRoot "app\CMakeLists.txt"
$cmakeText = Get-Content $cmakePath -Raw
foreach ($name in $manifest.entries.PSObject.Properties.Name) {
    $rel = "assets/artwork/" + $manifest.entries.$name.file
    if ($cmakeText -notlike ("*" + $rel + "*")) {
        Write-Fail ("manifest file not in RESOURCES: " + $rel)
    }
}
if ($cmakeText -notlike "*assets/artwork/artwork_manifest.json*") {
    Write-Fail "artwork_manifest.json not in RESOURCES"
}
Write-Host "PASS artwork-resources"

# 2c) Captions manifest. Empty entries is legal. Populated entries must
# carry text, sha256, subject_key; sha256 matches UTF-8 text; 4-6 words;
# at most 28 characters.
$captionsPath = Join-Path $ClientRoot "assets\captions\captions_manifest.json"
if (-not (Test-Path $captionsPath)) { Write-Fail "missing captions_manifest.json" }
$captions = Get-Content $captionsPath -Raw -Encoding UTF8 | ConvertFrom-Json
if (-not ($captions.PSObject.Properties.Name -contains "entries")) {
    Write-Fail "captions manifest has no entries object"
}
$capEntries = $captions.entries
if ($capEntries) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    foreach ($name in $capEntries.PSObject.Properties.Name) {
        $entry = $capEntries.$name
        if (-not $entry.text) { Write-Fail "captions entry $name missing text" }
        if (-not $entry.sha256) { Write-Fail "captions entry $name missing sha256" }
        if (-not $entry.subject_key) { Write-Fail "captions entry $name missing subject_key" }
        $bytes = [System.Text.Encoding]::UTF8.GetBytes([string]$entry.text)
        $hash = -join ($sha.ComputeHash($bytes) | ForEach-Object { $_.ToString("x2") })
        if ($hash -ne ([string]$entry.sha256).ToLowerInvariant()) {
            Write-Fail "captions sha256 mismatch for $name"
        }
        $words = @(([string]$entry.text) -replace '[.!?]+$','' -split '\s+' | Where-Object { $_ })
        if ($words.Count -lt 4 -or $words.Count -gt 6) {
            Write-Fail "captions entry $name word count $($words.Count)"
        }
        if (([string]$entry.text).Length -gt 28) {
            Write-Fail "captions entry $name over 28 chars"
        }
    }
}
if ($cmakeText -notlike "*assets/captions/captions_manifest.json*") {
    Write-Fail "captions_manifest.json not in RESOURCES"
}
Write-Host "PASS captions-manifest"

# 2d) Walk packs. Every JSON under assets/leaveby must say which half of the
# tree produced its minutes: `source` is required and must be exactly
# "placeholder" or "pipeline", so a file claiming neither fails rather than
# passing as either. On a pipeline file the per-port sha256 is recomputed from
# the canonical payload and compared.
#
# -TripPath adds the coverage pass: every port call the itinerary has must have
# a row in walk_manifest.json, and that manifest must be a pipeline export with
# a non-empty basis on each covered row. The port set is read out of the
# itinerary, so adding a port call cannot silently ship a day with a blank
# leave-by. The rules and their own rejection cases live in
# walk_pack_check.ps1; -SelfTest runs those cases first, because a gate whose
# rejections are never exercised is a gate nobody has seen work.
$walkCheck = Join-Path $ClientTools "walk_pack_check.ps1"
& $walkCheck -SelfTest
if ($LASTEXITCODE -ne 0) { Write-Fail "walk pack checker failed its own cases" }
& $walkCheck -Dir (Join-Path $ClientRoot "assets\leaveby") -CMakePath $cmakePath `
    -TripPath (Join-Path $ClientRoot "fixtures\escape_day6.json")
if ($LASTEXITCODE -ne 0) { Write-Fail "walk pack" }

# The hero ladder ends in a plate named for the day kind (features/today/HeroResolve.cpp),
# so the plate set has to be total over the vocabulary. It was four names typed
# by hand while every day kind was a cruise day kind; Phase G added `drive` and
# `rest` and nothing here noticed, so a road-trip day resolved HeroTier::Empty
# and painted bare ground. The list comes off the pack now, and a seventh day
# kind fails this step until it has a plate. Both directions: an orphan plate
# named for a kind the pack does not declare fails too.
# Packs are named YYYY.MM.N. Sorted as versions, never as strings: 2026.09.10
# sorts below 2026.09.2 lexicographically, which would gate against the older
# pack the day a second version lands.
$vocabPacks = @(Get-ChildItem (Join-Path $RepoRoot "kit\data\vocabulary\packs") -Filter "*.json" -File |
    Sort-Object { [version]$_.BaseName })
if ($vocabPacks.Count -lt 1) { Write-Fail "no vocabulary pack under kit/data/vocabulary/packs" }
$vocab = Get-Content $vocabPacks[-1].FullName -Raw | ConvertFrom-Json
$dayKinds = @($vocab.day_kinds)
if ($dayKinds.Count -lt 1) { Write-Fail "vocabulary pack declares no day_kinds" }
$plates = @($dayKinds | ForEach-Object { "plate_" + $_ + ".webp" })
$plateDir = Join-Path $ClientRoot "assets\placeholders"
foreach ($plate in $plates) {
    $disk = Join-Path $plateDir $plate
    if (-not (Test-Path $disk)) { Write-Fail ("missing plate: " + $plate) }
    $rel = "assets/placeholders/" + $plate
    if ($cmakeText -notlike ("*" + $rel + "*")) {
        Write-Fail ("plate not in RESOURCES: " + $rel)
    }
}
Get-ChildItem $plateDir -File | ForEach-Object {
    if ($plates -notcontains $_.Name) {
        Write-Fail ("plate names no day kind the vocabulary pack declares: " + $_.Name)
    }
}
Write-Host ("PASS plates " + $plates.Count + " day kind(s)")

# 2f) The three hand-kept qrc lists name the same client files.
#
# app/CMakeLists.txt carries the client assets twice - once as tp_alias_resource
# calls that fix the qrc path, once in the qt_add_qml_module RESOURCES block -
# and kit/cmake/TpAddTest.cmake carries the same set a third time, because a
# Feature or Client test may not link the app module and compiles its own copy
# of the prefix. Three hand-kept copies of one list drift silently: a fixture in
# the app list and not the test list is a file every test opens as missing, and
# a file with a RESOURCES entry and no alias lands at a qrc path nothing reads.
$aliasSet = @()
foreach ($m in [regex]::Matches($cmakeText, 'tp_alias_resource\(\s*"\$\{TP_CLIENT_ASSETS\}/([^"]+)"\s+"([^"]+)"')) {
    $aliasSet += $m.Groups[1].Value
    if ($m.Groups[1].Value -ne $m.Groups[2].Value) {
        Write-Fail ("alias path differs from source path: " + $m.Groups[1].Value + " -> " + $m.Groups[2].Value)
    }
}
$resourceSet = @()
foreach ($m in [regex]::Matches($cmakeText, '(?m)^\s*\$\{TP_CLIENT_ASSETS\}/(\S+)\s*$')) {
    $resourceSet += $m.Groups[1].Value
}
$testCmakePath = Join-Path $RepoRoot "kit\cmake\TpAddTest.cmake"
if (-not (Test-Path $testCmakePath)) { Write-Fail "missing kit/cmake/TpAddTest.cmake" }
$testCmakeText = Get-Content $testCmakePath -Raw
$testSet = @()
foreach ($m in [regex]::Matches($testCmakeText, '"\$\{_tp_client\}/([^"]+)"')) {
    $testSet += $m.Groups[1].Value
}
if ($aliasSet.Count -lt 1) { Write-Fail "no tp_alias_resource client entries in app/CMakeLists.txt" }
foreach ($pair in @(
    @{ Name = "RESOURCES"; Set = $resourceSet },
    @{ Name = "TpAddTest.cmake"; Set = $testSet })) {
    $missing = @($aliasSet | Where-Object { $pair.Set -notcontains $_ })
    $extra = @($pair.Set | Where-Object { $aliasSet -notcontains $_ })
    if ($missing.Count -gt 0) {
        Write-Fail ("client asset in the alias list but not " + $pair.Name + ": " + ($missing -join ", "))
    }
    if ($extra.Count -gt 0) {
        Write-Fail ("client asset in " + $pair.Name + " but not the alias list: " + ($extra -join ", "))
    }
}
foreach ($rel in $aliasSet) {
    if (-not (Test-Path (Join-Path $ClientRoot ($rel -replace "/", "\")))) {
        Write-Fail ("qrc list names a file that is not on disk: " + $rel)
    }
}
Write-Host ("PASS qrc-lists " + $aliasSet.Count + " client file(s)")

# 2b2) The synced-collection pack ships (I-2). `SyncedCollections::shipped()`
# opens ONE qrc path and answers an EMPTY registry when the resource is not
# there - fail-closed, and silent: a collection nothing declares may not leave
# the device, so a build that lost this file paints Pack read-only and says
# nothing about why. The pack is not under client/assets, so the alias
# cross-check above cannot see it; three places have to name the same file and
# the same alias, and this compares all three rather than trusting one.
$syncAlias = "assets/sync/synced_collections.json"
$syncQrc = ":/qt/qml/TripPlanner/" + $syncAlias
$appPackMatch = [regex]::Match($cmakeText,
    'set\(TP_SYNC_PACK\s*"\$\{CMAKE_SOURCE_DIR\}/([^"]+)"\s*\)')
if (-not $appPackMatch.Success) { Write-Fail "app/CMakeLists.txt does not set TP_SYNC_PACK" }
$appPack = $appPackMatch.Groups[1].Value
if (-not (Test-Path (Join-Path $RepoRoot ($appPack -replace "/", "\")))) {
    Write-Fail ("TP_SYNC_PACK names a file that is not on disk: " + $appPack)
}
if (-not $cmakeText.Contains('tp_alias_resource("${TP_SYNC_PACK}" "' + $syncAlias + '")')) {
    Write-Fail ("app/CMakeLists.txt does not alias the sync pack to " + $syncAlias)
}
if ($cmakeText -notmatch '(?m)^\s*\$\{TP_SYNC_PACK\}\s*$') {
    Write-Fail "TP_SYNC_PACK is not in the app qt_add_qml_module RESOURCES list"
}
# The test CMake carries its own copy, because a Client or Feature test may not
# link the app module and compiles its own resources.
$testPackMatch = [regex]::Match($testCmakeText,
    'set\(_tp_sync_pack\s*"\$\{CMAKE_SOURCE_DIR\}/([^"]+)"\s*\)')
if (-not $testPackMatch.Success) { Write-Fail "kit/cmake/TpAddTest.cmake does not set _tp_sync_pack" }
if ($testPackMatch.Groups[1].Value -ne $appPack) {
    Write-Fail ("the app ships " + $appPack + " and the tests compile " +
        $testPackMatch.Groups[1].Value)
}
if (-not $testCmakeText.Contains('QT_RESOURCE_ALIAS "' + $syncAlias + '"')) {
    Write-Fail ("kit/cmake/TpAddTest.cmake does not alias the sync pack to " + $syncAlias)
}
if ($testCmakeText -notmatch 'qt_add_resources\(\$\{target\} tp_sync_pack\s*PREFIX "/qt/qml/TripPlanner"') {
    Write-Fail "kit/cmake/TpAddTest.cmake does not add the sync pack under /qt/qml/TripPlanner"
}
# And the one reader. A prefix or an alias that moves without this constant is a
# device with no registry, which is the failure this whole step exists to catch.
$syncReaderPath = Join-Path $ClientRoot "sync\SyncedCollections.cpp"
if (-not (Test-Path $syncReaderPath)) { Write-Fail "missing client/sync/SyncedCollections.cpp" }
$syncReaderText = Get-Content $syncReaderPath -Raw
$readerMatch = [regex]::Match($syncReaderText, 'kShippedPackPath\s*=\s*"([^"]+)"')
if (-not $readerMatch.Success) { Write-Fail "client/sync/SyncedCollections.cpp names no kShippedPackPath" }
if ($readerMatch.Groups[1].Value -ne $syncQrc) {
    Write-Fail ("SyncedCollections reads " + $readerMatch.Groups[1].Value + ", the pack ships at " + $syncQrc)
}
Write-Host ("PASS sync-pack " + $appPack)

$assetRoots = @(
    @{ Root = Join-Path $ClientRoot "assets"; Prefix = $ClientRoot },
    @{ Root = Join-Path $RepoRoot "app\assets"; Prefix = (Join-Path $RepoRoot "app") }
)
foreach ($ar in $assetRoots) {
    if (-not (Test-Path $ar.Root)) { continue }
    Get-ChildItem $ar.Root -Recurse -File | ForEach-Object {
        if ($_.Name -match "LICENSE") { return }
        $rel = $_.FullName.Substring($ar.Prefix.Length).TrimStart("\").Replace("\", "/")
        if ($cmakeText -notlike ("*" + $rel + "*")) {
            Write-Fail ("unreferenced asset: " + $rel)
        }
    }
}
Write-Host "PASS asset-references"

# 3) Word budget
Invoke-Native { python (Join-Path $ClientTools "word_budget_check.py") }
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 4) Contrast
Invoke-Native { python (Join-Path $ClientTools "contrast_check.py") }
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 5) Configure + build
$BuildDir = Join-Path $RepoRoot "_work/build"
# VsDevCmd: Dad desk has VS 18 Community; GitHub windows-2022 runners ship
# VS 2022 Enterprise/BuildTools. Prefer the first existing path so CI and
# local gates share one script without weakening the missing-tool FAIL.
$VsDevCandidates = @(
    "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
)
$VsDev = $null
foreach ($cand in $VsDevCandidates) {
    if (Test-Path $cand) { $VsDev = $cand; break }
}
if (-not $VsDev) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $installPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($installPath) {
            $cand = Join-Path $installPath.Trim() "Common7\Tools\VsDevCmd.bat"
            if (Test-Path $cand) { $VsDev = $cand }
        }
    }
}
if (-not $VsDev) {
    Write-Host "FAIL missing VsDevCmd (tried:)"
    foreach ($cand in $VsDevCandidates) { Write-Host "  $cand" }
    Write-Host "  (plus vswhere if present)"
    exit 1
}
Write-Host ("VsDevCmd: " + $VsDev)

# Ninja: Dad desk has D:\SDKs\Qt\Tools\Ninja (C:\Qt may be empty); GitHub
# windows-2022 has neither Qt tree. Prefer NINJA/NINJA_EXE, then known dirs,
# then PATH / where.exe so CI and local gates share one script.
$NinjaDir = $null
$NinjaTried = [System.Collections.Generic.List[string]]::new()
foreach ($envName in @("NINJA_EXE", "NINJA")) {
    $hint = [Environment]::GetEnvironmentVariable($envName)
    if (-not $hint) { continue }
    $hint = $hint.Trim().Trim('"')
    $NinjaTried.Add("env:$envName=$hint") | Out-Null
    if ((Test-Path -LiteralPath $hint -PathType Leaf) -and ([IO.Path]::GetFileName($hint) -ieq "ninja.exe")) {
        $NinjaDir = [IO.Path]::GetDirectoryName((Resolve-Path -LiteralPath $hint).Path)
        break
    }
    $exe = Join-Path $hint "ninja.exe"
    if (Test-Path -LiteralPath $exe) {
        $NinjaDir = (Resolve-Path -LiteralPath $hint).Path
        break
    }
}
if (-not $NinjaDir) {
    $NinjaCandidates = @(
        "C:\Qt\Tools\Ninja",
        "D:\SDKs\Qt\Tools\Ninja",
        "C:\Program Files\CMake\bin",
        "C:\ProgramData\chocolatey\bin",
        "C:\Program Files\Ninja",
        "C:\Program Files (x86)\Ninja"
    )
    foreach ($cand in $NinjaCandidates) {
        $NinjaTried.Add($cand) | Out-Null
        if (Test-Path (Join-Path $cand "ninja.exe")) { $NinjaDir = $cand; break }
    }
}
if (-not $NinjaDir) {
    $cmd = Get-Command ninja -ErrorAction SilentlyContinue
    if ($cmd -and $cmd.Source -and (Test-Path -LiteralPath $cmd.Source)) {
        $NinjaTried.Add("Get-Command=$($cmd.Source)") | Out-Null
        $NinjaDir = [IO.Path]::GetDirectoryName($cmd.Source)
    }
}
if (-not $NinjaDir) {
    $whereOut = & where.exe ninja 2>$null | Select-Object -First 1
    if ($whereOut -and (Test-Path -LiteralPath $whereOut)) {
        $NinjaTried.Add("where.exe=$whereOut") | Out-Null
        $NinjaDir = [IO.Path]::GetDirectoryName($whereOut)
    }
}
if (-not $NinjaDir) {
    # CI runners (and a bare desk) may have no Qt/choco ninja. Fetch a pinned
    # portable build into _work once so cmake -G Ninja can run without a
    # workflow-scoped chocolatey install step.
    $portableDir = Join-Path $RepoRoot "_work/tools/ninja"
    $portableExe = Join-Path $portableDir "ninja.exe"
    $NinjaTried.Add("portable=$portableExe") | Out-Null
    if (-not (Test-Path -LiteralPath $portableExe)) {
        $zipUrl = "https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip"
        $zipPath = Join-Path $env:TEMP ("tp-ninja-win-" + [guid]::NewGuid().ToString("N").Substring(0, 8) + ".zip")
        Write-Host "Ninja: downloading portable $zipUrl"
        try {
            Invoke-WebRequest -Uri $zipUrl -OutFile $zipPath -UseBasicParsing
            New-Item -ItemType Directory -Force -Path $portableDir | Out-Null
            Expand-Archive -Path $zipPath -DestinationPath $portableDir -Force
        } catch {
            Write-Host ("FAIL ninja portable download: " + $_.Exception.Message)
        } finally {
            if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force -ErrorAction SilentlyContinue }
        }
    }
    if (Test-Path -LiteralPath $portableExe) {
        $NinjaDir = $portableDir
    }
}
if (-not $NinjaDir) {
    Write-Host "FAIL missing ninja.exe (tried:)"
    foreach ($cand in $NinjaTried) { Write-Host "  $cand" }
    Write-Host "  (plus Get-Command / where.exe if present)"
    exit 1
}
Write-Host ("Ninja: " + (Join-Path $NinjaDir "ninja.exe"))

# Qt kit: default C:\Qt\6.11.1\msvc2022_64 matches Dad desk. GitHub
# windows-2022 has no Qt tree. Prefer an existing kit (param, env, known
# dirs), else aqtinstall into C:\Qt so CMAKE_PREFIX_PATH stays on the pin
# without a workflow-scoped install step. aqtinstall 3.3.x cannot resolve
# Qt 6.11 Windows archives (repo layout change); pin a known-good commit.
function Test-TpQtConfig([string]$Prefix) {
    if (-not $Prefix) { return $false }
    $cfg = Join-Path $Prefix "lib\cmake\Qt6\Qt6Config.cmake"
    return (Test-Path -LiteralPath $cfg)
}
$QtTried = [System.Collections.Generic.List[string]]::new()
$QtTried.Add("param=$QtPrefix") | Out-Null
if (-not (Test-TpQtConfig $QtPrefix)) {
    foreach ($envName in @("CMAKE_PREFIX_PATH", "QT_ROOT", "QTDIR")) {
        $hint = [Environment]::GetEnvironmentVariable($envName)
        if (-not $hint) { continue }
        foreach ($part in ($hint -split ';')) {
            $part = $part.Trim().Trim('"')
            if (-not $part) { continue }
            $QtTried.Add("env:$envName=$part") | Out-Null
            if (Test-TpQtConfig $part) { $QtPrefix = $part; break }
        }
        if (Test-TpQtConfig $QtPrefix) { break }
    }
}
if (-not (Test-TpQtConfig $QtPrefix)) {
    foreach ($cand in @(
        "C:\Qt\6.11.1\msvc2022_64",
        "D:\SDKs\Qt\6.11.1\msvc2022_64"
    )) {
        $QtTried.Add($cand) | Out-Null
        if (Test-TpQtConfig $cand) { $QtPrefix = $cand; break }
    }
}
if (-not (Test-TpQtConfig $QtPrefix)) {
    # CI runners (and a bare desk) may have no Qt kit. Install the pinned
    # 6.11.1 msvc2022_64 desktop archives plus multimedia/shadertools/imageformats into
    # C:\Qt so the default CMAKE_PREFIX_PATH matches Dad and docs.
    $qtOut = "C:\Qt"
    $QtPrefix = Join-Path $qtOut "6.11.1\msvc2022_64"
    $QtTried.Add("aqt=$QtPrefix") | Out-Null
    $aqtPin = "git+https://github.com/miurahr/aqtinstall.git@16db45a70b5905ad596941b223469bc86a56901e"
    $py = $null
    $cmdPy = Get-Command python -ErrorAction SilentlyContinue
    if ($cmdPy -and $cmdPy.Source) { $py = $cmdPy.Source }
    if (-not $py) {
        $cmdPy3 = Get-Command py -ErrorAction SilentlyContinue
        if ($cmdPy3 -and $cmdPy3.Source) { $py = $cmdPy3.Source }
    }
    if (-not $py) {
        Write-Host "FAIL missing python (needed to aqtinstall Qt for CI)"
        foreach ($cand in $QtTried) { Write-Host "  $cand" }
        exit 1
    }
    Write-Host "Qt: downloading 6.11.1 win64_msvc2022_64 via aqt into $qtOut"
    $pipArgs = @("-m", "pip", "install", "--upgrade", $aqtPin)
    if ($py -like "*\py.exe" -or (Split-Path -Leaf $py) -ieq "py.exe") {
        & $py -3 @pipArgs
    } else {
        & $py @pipArgs
    }
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FAIL aqtinstall pip install"
        exit 1
    }
    # py7zr races on some Qt 6.11 Windows archives (Bad7zFile include/QtSvg).
    # Prefer an external 7-Zip extractor, then retry a few times with a clean
    # destination so a partial kit does not poison the next attempt.
    $seven = $null
    foreach ($name7 in @("7z", "7za")) {
        $cmd7 = Get-Command $name7 -ErrorAction SilentlyContinue
        if ($cmd7 -and $cmd7.Source) { $seven = $cmd7.Source; break }
    }
    if (-not $seven) {
        $choco7 = Get-Command choco -ErrorAction SilentlyContinue
        if ($choco7 -and $choco7.Source) {
            Write-Host "Qt: installing 7zip.portable via chocolatey for aqt --external"
            & $choco7.Source install 7zip.portable -y --no-progress
            $env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User")
            foreach ($name7 in @("7z", "7za")) {
                $cmd7 = Get-Command $name7 -ErrorAction SilentlyContinue
                if ($cmd7 -and $cmd7.Source) { $seven = $cmd7.Source; break }
            }
            if (-not $seven) {
                foreach ($cand7 in @(
                    "C:\ProgramData\chocolatey\bin\7z.exe",
                    "C:\Program Files\7-Zip\7z.exe"
                )) {
                    if (Test-Path -LiteralPath $cand7) { $seven = $cand7; break }
                }
            }
        }
    }
    if ($seven) {
        Write-Host ("Qt: aqt --external " + $seven)
    } else {
        Write-Host "Qt: NOTE no 7z on PATH; aqt will use py7zr (flaky on 6.11)"
    }
    $aqtOk = $false
    for ($attempt = 1; $attempt -le 3; $attempt++) {
        if (Test-Path -LiteralPath $QtPrefix) {
            Write-Host ("Qt: clearing partial kit before attempt " + $attempt)
            Remove-Item -LiteralPath $QtPrefix -Recurse -Force -ErrorAction SilentlyContinue
        }
        $aqtArgs = @(
            "-m", "aqt", "install-qt",
            "windows", "desktop", "6.11.1", "win64_msvc2022_64",
            "-O", $qtOut,
            "-m", "qtmultimedia", "qtshadertools", "qtimageformats"
        )
        if ($seven) { $aqtArgs += @("--external", $seven) }
        Write-Host ("Qt: aqt install-qt attempt " + $attempt + "/3")
        if ($py -like "*\py.exe" -or (Split-Path -Leaf $py) -ieq "py.exe") {
            & $py -3 @aqtArgs
        } else {
            & $py @aqtArgs
        }
        $aqtExit = $LASTEXITCODE
        if ($aqtExit -eq 0 -and (Test-TpQtConfig $QtPrefix)) {
            $aqtOk = $true
            break
        }
        Write-Host ("NOTE aqt install-qt attempt " + $attempt + " failed (exit " + $aqtExit + ")")
        Start-Sleep -Seconds 5
    }
    if (-not $aqtOk) {
        Write-Host "FAIL aqt install-qt"
        exit 1
    }
}
if (-not (Test-TpQtConfig $QtPrefix)) {
    Write-Host "FAIL missing Qt6Config.cmake (tried:)"
    foreach ($cand in $QtTried) { Write-Host "  $cand" }
    Write-Host "  (plus aqtinstall into C:\Qt\6.11.1\msvc2022_64 if reached)"
    exit 1
}
Write-Host ("Qt kit resolved: " + $QtPrefix)

$configure = @"
call "$VsDev" -arch=amd64 -host_arch=amd64 >nul
set PATH=$NinjaDir;%PATH%
cmake -S "$RepoRoot" -B "$BuildDir" -G Ninja -DCMAKE_BUILD_TYPE=$Config -DCMAKE_PREFIX_PATH="$QtPrefix" -DCMAKE_MAKE_PROGRAM="$NinjaDir\ninja.exe"
if errorlevel 1 exit /b 1
cmake --build "$BuildDir" --config $Config
if errorlevel 1 exit /b 1
"@
$cmdPath = Join-Path $env:TEMP "tp-verify-ui-build.cmd"
$script:TempFiles += $cmdPath
Set-Content -Path $cmdPath -Value $configure -Encoding ASCII
Invoke-Native { cmd /c $cmdPath }
if ($LASTEXITCODE -ne 0) {
    Write-Host "FAIL build"
    Remove-TempFiles
    exit 1
}
Write-Host "PASS build"

# 5b) qmllint. The QML module declares its DEPENDENCIES, so qmllint can resolve
# every Controls type. A warning fails the target, and the target fails the gate.
$lint = @"
call "$VsDev" -arch=amd64 -host_arch=amd64 >nul
set PATH=$NinjaDir;%PATH%
cmake --build "$BuildDir" --target all_qmllint
if errorlevel 1 exit /b 1
"@
$lintPath = Join-Path $env:TEMP "tp-verify-ui-qmllint.cmd"
$script:TempFiles += $lintPath
Set-Content -Path $lintPath -Value $lint -Encoding ASCII
Invoke-Native { cmd /c $lintPath }
if ($LASTEXITCODE -ne 0) { Write-Fail "qmllint" }
Write-Host "PASS qmllint"

$exe = Join-Path $BuildDir "TripPlannerApp.exe"
if (-not (Test-Path $exe)) {
    $exe = Join-Path $BuildDir "$Config\TripPlannerApp.exe"
}
if (-not (Test-Path $exe)) { Write-Fail "missing exe" }
Write-Host "PASS exe-present"

# 5c) Qt runtime pin. Explorer launches the raw build-tree exe. Without a
# local runtime, ambient PATH can load Perforce 6.5.3 or another C:\Qt kit.
# Invoke with -File so the child exit code reaches LASTEXITCODE.
$runtimeScript = Join-Path $ClientTools "check-qt-runtime.ps1"
Invoke-Native {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $runtimeScript -Exe $exe -QtPrefix $QtPrefix
}
if ($LASTEXITCODE -ne 0) { Write-Fail "qt-runtime" }

$shortcutScript = Join-Path $ClientTools "repair-start-menu-shortcut.ps1"
if (Test-Path $shortcutScript) {
    # -Exe is not optional here. Without it the shortcut writer resolved its own
    # build tree, found client/_work/build, and pinned the Start Menu tile to a
    # binary this gate never built - while printing PASS.
    Invoke-Native {
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $shortcutScript -QtPrefix $QtPrefix -Exe $exe
    }
    if ($LASTEXITCODE -ne 0) { Write-Fail "start-menu-shortcut" }
    Write-Host "PASS start-menu-shortcut"
}

# 6) Test build. A separate build tree, because the coverage tool needs PDBs and
# unoptimized code. The Release app tree above carries neither.
    $TestBuildDir = Join-Path $RepoRoot "_work/build-tests"
$testBuild = @"
call "$VsDev" -arch=amd64 -host_arch=amd64 >nul
set PATH=$NinjaDir;%PATH%
cmake -S "$RepoRoot" -B "$TestBuildDir" -G Ninja -DCMAKE_BUILD_TYPE=$TestConfig -DTP_BUILD_TESTS=ON -DCMAKE_PREFIX_PATH="$QtPrefix" -DCMAKE_MAKE_PROGRAM="$NinjaDir\ninja.exe"
if errorlevel 1 exit /b 1
cmake --build "$TestBuildDir"
if errorlevel 1 exit /b 1
"@
$testCmdPath = Join-Path $env:TEMP "tp-verify-ui-testbuild.cmd"
$script:TempFiles += $testCmdPath
Set-Content -Path $testCmdPath -Value $testBuild -Encoding ASCII
Invoke-Native { cmd /c $testCmdPath }
if ($LASTEXITCODE -ne 0) { Write-Fail "test build" }
Write-Host "PASS test-build"

# 6b) Width-class matrix (TDD 01 step 3.12, gap S32). This gate used to exercise
# one form factor. The matrix suite drives the shell at every class app-spec 3.1
# names and at 200 percent text scale, and the checker cross-checks the classes
# it covers against the normative table in kit/LayoutCatalogue.cpp, so a class
# cannot leave the matrix quietly. -SelfTest runs its own rejection cases first.
$widthCheck = Join-Path $ClientTools "width_class_check.ps1"
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $widthCheck -SelfTest }
if ($LASTEXITCODE -ne 0) { Write-Fail "width class checker failed its own cases" }
Invoke-Native {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $widthCheck `
        -RepoRoot $RepoRoot -TestBuildDir $TestBuildDir -CTestExe $CTestExe
}
if ($LASTEXITCODE -ne 0) { Write-Fail "width-class-matrix" }

# 6c) Text-scale routing (app-spec 2.3, gap S31, defect D-7). The matrix above
# proves the type it can see doubles at 200 percent. This step proves no shipped
# QML file opted a label out with a literal size, on a screen the matrix does not
# happen to have open. -SelfTest runs its own rejection cases first.
$textScaleCheck = Join-Path $ClientTools "text_scale_check.ps1"
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $textScaleCheck -SelfTest }
if ($LASTEXITCODE -ne 0) { Write-Fail "text scale checker failed its own cases" }
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $textScaleCheck -RepoRoot $RepoRoot }
if ($LASTEXITCODE -ne 0) { Write-Fail "text-scale" }

# 7) Tests + line coverage in one run.
# OpenCppCoverage drives ctest with --cover_children, so the per-test environment
# that tests\CMakeLists.txt sets (offscreen platform, Qt bin on PATH) still applies
# and this gate keeps no second copy of it. ctest's exit code passes through the
# coverage tool, so a test failure and a coverage shortfall stay distinguishable.
if (-not (Test-Path $CTestExe)) { Write-Fail "missing ctest at $CTestExe" }
if ($CoverageExe -eq "") {
    # OpenCppCoverage: Dad desk has Program Files; GitHub windows-2022 has none.
    # Prefer param, known dirs, PATH, then chocolatey (runners ship choco and
    # are admin), then a silent NSIS install of the pinned 0.9.9.0 release.
    # Keeps the fix in tools/ so the gate works without workflow scope.
    $occCandidates = @(
        "C:\Program Files\OpenCppCoverage\OpenCppCoverage.exe",
        "C:\Users\kelby\Tools\OpenCppCoverage\OpenCppCoverage.exe",
        (Join-Path $RepoRoot "_work\tools\OpenCppCoverage\OpenCppCoverage.exe")
    )
    foreach ($cand in $occCandidates) {
        if ($cand -and (Test-Path -LiteralPath $cand)) { $CoverageExe = $cand; break }
    }
    if ($CoverageExe -eq "") {
        $cmdOcc = Get-Command OpenCppCoverage -ErrorAction SilentlyContinue
        if ($cmdOcc -and $cmdOcc.Source -and (Test-Path -LiteralPath $cmdOcc.Source)) {
            $CoverageExe = $cmdOcc.Source
        }
    }
    if ($CoverageExe -eq "" -or -not (Test-Path -LiteralPath $CoverageExe)) {
        $choco = Get-Command choco -ErrorAction SilentlyContinue
        if ($choco -and $choco.Source) {
            Write-Host "OpenCppCoverage: installing via chocolatey (opencppcoverage 0.9.9)"
            & $choco.Source install opencppcoverage --version 0.9.9 -y --no-progress
            if ($LASTEXITCODE -ne 0) {
                Write-Host ("NOTE choco install opencppcoverage exit " + $LASTEXITCODE)
            }
            foreach ($cand in $occCandidates) {
                if ($cand -and (Test-Path -LiteralPath $cand)) { $CoverageExe = $cand; break }
            }
            if ($CoverageExe -eq "") {
                $cmdOcc = Get-Command OpenCppCoverage -ErrorAction SilentlyContinue
                if ($cmdOcc -and $cmdOcc.Source -and (Test-Path -LiteralPath $cmdOcc.Source)) {
                    $CoverageExe = $cmdOcc.Source
                }
            }
        }
    }
    if ($CoverageExe -eq "" -or -not (Test-Path -LiteralPath $CoverageExe)) {
        $occUrl = "https://github.com/OpenCppCoverage/OpenCppCoverage/releases/download/release-0.9.9.0/OpenCppCoverageSetup-x64-0.9.9.0.exe"
        $occSetup = Join-Path $env:TEMP ("tp-occ-setup-" + [guid]::NewGuid().ToString("N").Substring(0, 8) + ".exe")
        $occDir = Join-Path $RepoRoot "_work\tools\OpenCppCoverage"
        Write-Host "OpenCppCoverage: downloading $occUrl"
        try {
            Invoke-WebRequest -Uri $occUrl -OutFile $occSetup -UseBasicParsing
            New-Item -ItemType Directory -Force -Path $occDir | Out-Null
            # Same silentArgs as the chocolatey package; /DIR pins a repo-local tree.
            $pOcc = Start-Process -FilePath $occSetup -ArgumentList @(
                "/VERYSILENT",
                "/SUPPRESSMSGBOXES",
                "/NORESTART",
                "/SP-",
                ("/DIR=" + $occDir)
            ) -Wait -PassThru
            if ($pOcc.ExitCode -ne 0) {
                Write-Host ("NOTE OpenCppCoverage NSIS exit " + $pOcc.ExitCode + "; trying default Program Files install")
                $pOcc2 = Start-Process -FilePath $occSetup -ArgumentList @(
                    "/VERYSILENT",
                    "/SUPPRESSMSGBOXES",
                    "/NORESTART",
                    "/SP-"
                ) -Wait -PassThru
                if ($pOcc2.ExitCode -ne 0) {
                    Write-Host ("NOTE OpenCppCoverage default NSIS exit " + $pOcc2.ExitCode)
                }
            }
        } catch {
            Write-Host ("NOTE OpenCppCoverage download/install: " + $_.Exception.Message)
        } finally {
            if (Test-Path -LiteralPath $occSetup) { Remove-Item -LiteralPath $occSetup -Force -ErrorAction SilentlyContinue }
        }
        foreach ($cand in @(
            (Join-Path $occDir "OpenCppCoverage.exe"),
            "C:\Program Files\OpenCppCoverage\OpenCppCoverage.exe"
        )) {
            if (Test-Path -LiteralPath $cand) { $CoverageExe = $cand; break }
        }
    }
}
if ($CoverageExe -eq "" -or -not (Test-Path -LiteralPath $CoverageExe)) {
    Write-Fail "missing OpenCppCoverage - install it or pass -CoverageExe"
}
if ($MinBranchCoverage -gt 0) {
    Write-Host "NOTE MSVC and OpenCppCoverage report no branch number; -MinBranchCoverage is ignored"
}

$covXml = Join-Path $env:TEMP ("tp-verify-ui-coverage-" + [guid]::NewGuid().ToString("N").Substring(0, 8) + ".xml")
$script:TempFiles += $covXml
$SrcDirs = @(
    (Join-Path $RepoRoot "kit"),
    (Join-Path $RepoRoot "client"),
    (Join-Path $RepoRoot "host"),
    (Join-Path $RepoRoot "features"),
    (Join-Path $RepoRoot "app")
)
$covArgs = @(
    "--quiet",
    "--cover_children"
)
foreach ($d in $SrcDirs) { $covArgs += @("--sources", $d) }
$covArgs += @(
    "--excluded_sources", $TestBuildDir,
    "--excluded_sources", (Join-Path $RepoRoot "_work"),
    "--excluded_sources", (Join-Path $ClientRoot "_work"),
    "--excluded_sources", (Join-Path $RepoRoot "app\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "kit\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "client\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "host\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "features\today\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "features\leave-by\tests"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture-qt\QtMediaSource.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture-qt\JpegExif.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture-qt\CameraPermissions.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture-qt\QtScreenMedia.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OnnxFaceBackend.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OrtSession.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OrtRuntime.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\capture\blockhash.c"),
    "--excluded_sources", (Join-Path $RepoRoot "kit\vendor"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OcecEyeBackend.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "client\vision-onnx\OnnxScreenBackend.cpp"),
    "--excluded_sources", (Join-Path $RepoRoot "host\pb_hooks"),
    "--excluded_sources", (Join-Path $RepoRoot "host\pb_migrations"),
    "--excluded_sources", $QtPrefix,
    "--export_type", "cobertura:$covXml",
    "--", $CTestExe, "--test-dir", $TestBuildDir, "--output-on-failure"
)
# A failing ctest writes to stderr. Under "Stop" that would raise NativeCommandError
# and kill the script before it can name the reason, which is why this runs inside
# Invoke-Native like every other native call.
# ToString() keeps stderr lines as plain text; otherwise they print as error records.
$ctestText = ((Invoke-Native {
    & $CoverageExe $covArgs 2>&1 | ForEach-Object { $_.ToString() }
}) -join "`r`n")
$ctestExit = $LASTEXITCODE
Write-Host $ctestText

# Fail closed: require a parseable ctest summary. Never assume the suite ran.
$testsTotal = $null
$testsFailed = $null
if ($ctestText -match '(?m)^\s*\d+% tests passed,\s*(\d+) tests failed out of\s*(\d+)') {
    $testsFailed = [int]$Matches[1]
    $testsTotal = [int]$Matches[2]
}
if ($null -eq $testsTotal) {
    Write-Fail "could not parse the ctest summary (fail closed) - exit $ctestExit"
}
if ($testsTotal -lt 1) { Write-Fail "ctest ran zero tests" }
if ($testsFailed -ne 0) {
    $failedTests = @()
    foreach ($row in ($ctestText -split "`r?`n")) {
        if ($row -match '^\s*\d+\s*-\s*(\S+)\s*\(') { $failedTests += $Matches[1] }
    }
    $why = ""
    if ($failedTests.Count -gt 0) { $why = " - " + ($failedTests -join ", ") }
    Write-Fail ("tests failed: {0}/{1} passed, {2} failed (ctest exit {3}){4}" -f `
        ($testsTotal - $testsFailed), $testsTotal, $testsFailed, $ctestExit, $why)
}
if ($ctestExit -ne 0) {
    # Every test passed, so the nonzero code came from the run itself, not from a test.
    Write-Fail "test run exited $ctestExit while every test passed (fail closed)"
}
Write-Host ("PASS tests {0}/{0}" -f $testsTotal)

# 8) Line coverage floor.
# The report holds one package per test executable, so the same source file appears
# once per executable. The document-level line-rate therefore counts every file four
# times and understates the truth. Union the per-line hits by file instead.
if (-not (Test-Path $covXml)) { Write-Fail "coverage report was not written (fail closed)" }
$covered = @{}
$known = @{}
try {
    $xml = New-Object System.Xml.XmlDocument
    $xml.Load($covXml)
    foreach ($cls in $xml.SelectNodes("//class")) {
        $file = $cls.GetAttribute("filename")
        if (-not $file) { continue }
        $key = $file.ToLower()
        if (-not $known.ContainsKey($key)) {
            $known[$key] = New-Object 'System.Collections.Generic.HashSet[int]'
            $covered[$key] = New-Object 'System.Collections.Generic.HashSet[int]'
        }
        foreach ($ln in $cls.SelectNodes("lines/line")) {
            $n = [int]$ln.GetAttribute("number")
            [void]$known[$key].Add($n)
            if ([int]$ln.GetAttribute("hits") -gt 0) { [void]$covered[$key].Add($n) }
        }
    }
} catch {
    Write-Fail ("could not read the coverage report (fail closed): " + $_.Exception.Message)
}
if ($known.Keys.Count -lt 1) { Write-Fail "coverage report named no source file (fail closed)" }

# A source file the tests never load reports nothing at all. Treat that silence as
# zero, not as an absent row, or a wholly untested file would raise the average.
# main.cpp defines main(), and AppServices.cpp is the body it calls, so no
# test binary can link either.
# FaceProbe.cpp is the device-only arm64 probe; no ctest binary can link it.
# QtMediaSource.cpp is the Multimedia wrapper; hardware lines are not a ctest path.
# JpegExif.cpp and CameraPermissions.cpp are the same class of file: the JPEG
# writer and the Android consent calls are not a ctest path.
# QtScreenMedia.cpp is the Brief 19 clip decoder, the same class of file: a real
# decode needs a real video file and a decoder on the machine, and neither is a
# ctest path. What CAN be executed is executed - client/tests/tst_qt_capture_sources.cpp
# runs the shipped arm offscreen (a file that is not a video decodes to no
# frames, which holds the clip back) and pins the shape of the file, including
# that it never plays, never pumps the caller's event loop and bounds every
# wait. Everything that decides anything lives in VideoSampler.cpp and
# ScreeningService.cpp, which ARE measured.
# OnnxFaceBackend.cpp is the ONNX wrapper; ctest never loads yunet/sface.
# OrtSession.cpp is the shared ORT bootstrap; ctest never loads models.
# OrtRuntime.cpp is the process-wide Ort::Env owner on top of OrtSession; the
# same class of file - ctest never loads ONNX weights, so its initialize and
# session arms are not a measurable path.
# blockhash.c is vendored MIT C; malloc-fail arms are not a ctest path.
# kit/vendor/ is vendored from kvp-shared. Its coverage is the kvp-shared gate's
# (core-kernel and store both have their own ctest targets there);
# host/tools/sync-vendored.mjs proves every copy here is the text that gate
# measured, byte for byte.
# OcecEyeBackend.cpp is the ONNX wrapper; ctest never loads ocec.onnx.
# OnnxScreenBackend.cpp is the ONNX wrapper for Brief 19 screening; ctest never
# loads clip_vision_int8.onnx, which is not even in git. Everything it would
# otherwise decide lives in ScreenPrompts.cpp and ScreenImagePrep.cpp, which
# ARE measured, and app/tests/tst_models.cpp fails if a decision moves in here.
$missing = @()
$rootPrefix = $RepoRoot.ToLower()
foreach ($d in $SrcDirs) {
    Get-ChildItem -Path $d -Recurse -Include *.cpp -ErrorAction SilentlyContinue | ForEach-Object {
        if ($_.Name -ieq "main.cpp") { return }
        if ($_.Name -ieq "AppServices.cpp") { return }
        if ($_.Name -ieq "FaceProbe.cpp") { return }
        if ($_.Name -ieq "QtMediaSource.cpp") { return }
        if ($_.Name -ieq "JpegExif.cpp") { return }
        if ($_.Name -ieq "CameraPermissions.cpp") { return }
        if ($_.Name -ieq "QtScreenMedia.cpp") { return }
        if ($_.Name -ieq "OnnxFaceBackend.cpp") { return }
        if ($_.Name -ieq "OrtSession.cpp") { return }
        if ($_.Name -ieq "OrtRuntime.cpp") { return }
        if ($_.Name -ieq "OcecEyeBackend.cpp") { return }
        if ($_.Name -ieq "OnnxScreenBackend.cpp") { return }
        if ($_.FullName -match '[\\/]vendor[\\/]') { return }
        if ($_.FullName -match '[\\/]tests[\\/]') { return }
        if ($_.FullName -match '[\\/]pb_hooks[\\/]') { return }
        if ($_.FullName -match '[\\/]_work[\\/]') { return }
        if ($_.FullName -match '[\\/]CMakeFiles[\\/]') { return }
        $rel = $_.FullName.ToLower()
        if ($rel.StartsWith($rootPrefix)) { $rel = $rel.Substring($rootPrefix.Length).TrimStart("\") }
        $found = $false
        foreach ($k in $known.Keys) { if ($k.EndsWith($rel)) { $found = $true; break } }
        if (-not $found) { $missing += $_.FullName }
    }
}
if ($missing.Count -gt 0) {
    Write-Host "Source files with no coverage data at all:"
    foreach ($m in $missing) { Write-Host ("  " + $m) }
    Write-Fail ("{0} source file(s) were never loaded by a test (fail closed)" -f $missing.Count)
}

$totalLines = 0
$totalHit = 0
foreach ($k in $known.Keys) {
    $totalLines += $known[$k].Count
    $totalHit += $covered[$k].Count
}
if ($totalLines -lt 1) { Write-Fail "coverage report held zero measurable lines (fail closed)" }
# Truncate, never round up: 98.999 must not print as 99.00.
$lineCov = [math]::Truncate(($totalHit / $totalLines) * 10000) / 100

if ($lineCov -lt $MinLineCoverage) {
    $offenders = @()
    foreach ($k in ($known.Keys | Sort-Object)) {
        $t = $known[$k].Count
        if ($t -lt 1) { continue }
        $r = [math]::Truncate(($covered[$k].Count / $t) * 10000) / 100
        if ($r -lt $MinLineCoverage) {
            $offenders += ("{0} line {1} ({2}/{3})" -f $k, $r, $covered[$k].Count, $t)
        }
    }
    Write-Host "Files under the coverage floor:"
    foreach ($o in $offenders) { Write-Host ("  " + $o) }
    Write-Fail ("coverage below floor: line {0}/{1} (branch not measured on MSVC)" -f $lineCov, $MinLineCoverage)
}

Remove-TempFiles
Write-Host ("PASS verify-ui  tests {0}/{0}  coverage line {1} floor {2}  branch n/a (MSVC reports no branch number)" -f `
    $testsTotal, $lineCov, $MinLineCoverage)
exit 0
