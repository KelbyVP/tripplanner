# Dot-sourced by tools/verify-ui.ps1. Runs in that script's scope.
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a
# UTF-8 em dash decodes to a curly quote that terminates a string early.
# Do not exit 0 from here: that would end the orchestrator on the success path.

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
# carry text, sha256, and subject_key; sha256 matches UTF-8 text. The
# word and character limits are min_words, max_words, and max_chars in
# the caption voice pack.
$captionVoicePack = Join-Path $RepoRoot "kit\data\caption_voice\packs\2026.08.1.json"
if (-not (Test-Path $captionVoicePack)) { Write-Fail "missing caption voice pack" }
$captionVoice = Get-Content $captionVoicePack -Raw -Encoding UTF8 | ConvertFrom-Json
if ($null -eq $captionVoice.min_words -or $null -eq $captionVoice.max_words -or $null -eq $captionVoice.max_chars) {
    Write-Fail "caption voice pack has no length limits"
}
$captionMinWords = [int]$captionVoice.min_words
$captionMaxWords = [int]$captionVoice.max_words
$captionMaxChars = [int]$captionVoice.max_chars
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
        if ($words.Count -lt $captionMinWords -or $words.Count -gt $captionMaxWords) {
            Write-Fail "captions entry $name word count $($words.Count)"
        }
        if (([string]$entry.text).Length -gt $captionMaxChars) {
            Write-Fail "captions entry $name over $captionMaxChars chars"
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
# leave-by. The rules live in walk_pack_check.ps1. The rejection cases
# live in tst_walk_pack_check.ps1 and run first, because a gate whose
# rejections are never exercised is a gate nobody has seen work.
$walkSelfTest = Join-Path $ClientTools "tst_walk_pack_check.ps1"
& $walkSelfTest
if ($LASTEXITCODE -ne 0) { Write-Fail "walk pack checker failed its own cases" }
$walkCheck = Join-Path $ClientTools "walk_pack_check.ps1"
& $walkCheck -Dir (Join-Path $ClientRoot "assets\leaveby") -CMakePath $cmakePath `
    -TripPath (Join-Path $ClientRoot "fixtures\escape_day6.json")
if ($LASTEXITCODE -ne 0) { Write-Fail "walk pack" }

# The hero ladder ends in a plate named for the day kind (kit/HeroResolve.cpp),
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
# app/CMakeLists.txt is not the only place an app asset is wired.
# clip_vision_int8.onnx lives in app/cmake/TpOnnxRuntime.cmake (desktop
# screening; omitted from the Android package on purpose).
$assetRefText = $cmakeText
$appCmakeDir = Join-Path $RepoRoot "app\cmake"
if (Test-Path $appCmakeDir) {
    Get-ChildItem $appCmakeDir -Filter *.cmake -File | ForEach-Object {
        $assetRefText += "`n" + (Get-Content $_.FullName -Raw)
    }
}
foreach ($ar in $assetRoots) {
    if (-not (Test-Path $ar.Root)) { continue }
    Get-ChildItem $ar.Root -Recurse -File | ForEach-Object {
        if ($_.Name -match "LICENSE") { return }
        $rel = $_.FullName.Substring($ar.Prefix.Length).TrimStart("\").Replace("\", "/")
        if ($assetRefText -notlike ("*" + $rel + "*")) {
            Write-Fail ("unreferenced asset: " + $rel)
        }
    }
}
Write-Host "PASS asset-references"

# 3) Word budget
Invoke-Native { python (Join-Path $ClientTools "word_budget_check.py") }
if ($LASTEXITCODE -ne 0) { Write-Fail "word budget" }

# 4) Contrast
Invoke-Native { python (Join-Path $ClientTools "contrast_check.py") }
if ($LASTEXITCODE -ne 0) { Write-Fail "contrast" }
