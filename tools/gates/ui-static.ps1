# 1) No-network greps. Host channel C++ and tst_artwork_channel may use QNetwork.
# QML and all other C++ stay off the network (Brief 06b K7, K20).
# client\qml is a QML root the app and features scans do not cover.
# A scheme string joined to "//host" is still a URL. startsWith("https:")
# has no following "//" and must not match $splitUrl.
$splitUrl = '["'']https?:["'']\)?\s*\+?\s*(?:QStringLiteral\(|QLatin1String\()?\s*["'']//'
$netAllow = @(
    @{ Rel = "host\DriveUploadTransport.cpp"; Reason = "Drive consent endpoint"; Token = "https://" },
    @{ Rel = "host\DriveHttp.cpp"; Reason = "Drive token, about, and files endpoints"; Token = "https://" },
    @{ Rel = "host\DriveOAuth.cpp"; Reason = "Drive scope URL"; Token = "https://" },
    @{ Rel = "host\DriveOAuth.h"; Reason = "Drive scope URL"; Token = "https://" },
    @{ Rel = "host\ProductionEndpoints.h"; Reason = "shipped PocketBase and screening model endpoints"; Token = "https://" },
    @{ Rel = "host\UpdateService.h"; Reason = "update feed"; Token = "https://" },
    @{ Rel = "CMakeLists.txt"; Reason = "FetchContent pin _ANDROID_OPENSSL_URL"; Token = "_ANDROID_OPENSSL_URL" }
)
function Find-NetAllow([string]$rel) {
    foreach ($row in $script:netAllow) {
        if ($row.Rel -eq $rel) { return $row }
    }
    return $null
}
$netHits = @()
$qmlRoots = @(
    (Join-Path $RepoRoot "app\qml"),
    (Join-Path $RepoRoot "client\qml"),
    (Join-Path $RepoRoot "features")
)
foreach ($qmlRoot in $qmlRoots) {
    if (-not (Test-Path $qmlRoot)) { continue }
    Get-ChildItem -Path $qmlRoot -Recurse -Include *.qml -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/]tests[\\/]'
    } | ForEach-Object {
        $hits = Select-String -Path $_.FullName -Pattern "XMLHttpRequest|WebSocket|http://|https://|QNetwork|:8091|$splitUrl" -AllMatches
        foreach ($h in $hits) { $netHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }
    }
}
$cppHomes = @("kit", "client", "features", "app")
foreach ($keelHome in $cppHomes) {
    $homePath = Join-Path $RepoRoot $keelHome
    if (-not (Test-Path $homePath)) { continue }
    # kit/vendor/ is skipped, and only for the WORD sweep. Its text is the
    # kvp-shared gate's, host/tools/sync-vendored.mjs fails the build if a byte
    # of it differs from the source of truth, and editing a comment here to
    # satisfy a grep is exactly what that gate exists to stop. The structural
    # half of "no network" still covers these targets: tp_forbid_network is
    # called on every target in kit/CMakeLists.txt that builds vendored sources,
    # so a vendored library that reached for Qt6::Network would fail to
    # configure. That is not prose any more - "every vendored library is built
    # by a target that forbids the network" in
    # host/tests/tools/vendor_sync.test.js derives the target list from
    # kit/CMakeLists.txt and fails when one of them skips the call, and its
    # sibling fails if a second `vendor` directory appears under another home
    # and quietly inherits this exemption.
    Get-ChildItem -Path $homePath -Recurse -Include *.cpp,*.h -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/]tests[\\/]' -and $_.FullName -notmatch '[\\/]vendor[\\/]'
    } | ForEach-Object {
        $hits = Select-String -Path $_.FullName -Pattern "QNetwork|QHttp|:8091|http://|https://|$splitUrl" -AllMatches
        foreach ($h in $hits) { $netHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }
    }
}
$hostRoot = Join-Path $RepoRoot "host"
if (Test-Path $hostRoot) {
    Get-ChildItem -Path $hostRoot -Recurse -Include *.cpp,*.h -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/]tests[\\/]'
    } | ForEach-Object {
        # Build the repo-relative path the way the CMake scan above does:
        # if the path starts with the repo root, take the substring after it
        # and TrimStart the backslash. PowerShell 5.1 leaves backslashes, so
        # compare to backslash-joined names, never to a forward-slash suffix.
        $rel = $_.FullName
        if ($rel.StartsWith($RepoRoot)) {
            $rel = $rel.Substring($RepoRoot.Length).TrimStart("\")
        }
        # https:// is waived only in a cited file, and only when every match
        # on the line is that token. A split, http://, the live port, or the
        # live address on the same line still fails.
        $entry = Find-NetAllow $rel
        $hits = Select-String -Path $_.FullName -Pattern ":8091|100\.102\.12\.105|http://|https://|QWebSocket|$splitUrl" -AllMatches
        foreach ($h in $hits) {
            $waive = $false
            if ($entry -and $entry.Token -eq "https://") {
                $waive = @($h.Matches).Count -gt 0
                foreach ($m in $h.Matches) {
                    if ($m.Value -ne "https://") { $waive = $false }
                }
            }
            if ($waive) { continue }
            $netHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())"
        }
    }
}
$channelTest = Join-Path $RepoRoot "host\tests\tst_artwork_channel.cpp"
if (Test-Path $channelTest) {
    $hits = Select-String -Path $channelTest -Pattern ":8091"
    foreach ($h in $hits) { $netHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }
}
# CMake: skip FATAL_ERROR. Allow Qt6::Network on TripPlannerNetwork and
# on tst_artwork_channel. Still fail https:// and Qt6::Http.
Get-ChildItem -Path $RepoRoot -Recurse -Filter CMakeLists.txt -ErrorAction SilentlyContinue | Where-Object {
    $_.FullName -notmatch '[\\/](node_modules|_work|_local|_verify|build)[\\/]'
} | ForEach-Object {
    $hits = Select-String -Path $_.FullName -Pattern "find_package\(Qt6.*Network|Qt6::Network|Qt6::Http|http://|https://|$splitUrl" -AllMatches
    foreach ($h in $hits) {
        if ($h.Line -match "FATAL_ERROR" -or $h.Line.Trim().StartsWith("#")) { continue }
        $line = $h.Line
        $rel = $h.Path
        if ($rel.StartsWith($RepoRoot)) {
            $rel = $rel.Substring($RepoRoot.Length).TrimStart("\")
        }
        $isHttpLiteral = ($line -match "http://|https://|Qt6::Http")
        $isSplit = ($line -match $splitUrl)
        $isNetwork = ($line -match "Qt6::Network|find_package\(Qt6.*Network")
        # The openssl FetchContent pin is a split on purpose. A real http
        # URL on that same line is not the pin.
        if ($isSplit -and -not $isHttpLiteral -and $rel -eq "CMakeLists.txt" -and $line -match "_ANDROID_OPENSSL_URL") {
            continue
        }
        if ($isNetwork -and -not $isHttpLiteral -and -not $isSplit) {
            $rel = $h.Path
            if ($rel.StartsWith($RepoRoot)) {
                $rel = $rel.Substring($RepoRoot.Length).TrimStart("\")
            }
            $allow = $false
            if ($rel -eq "CMakeLists.txt" -and $line -match "find_package\(Qt6") { $allow = $true }
            if ($rel -eq "CMakeLists.txt" -and $line -match "_lib MATCHES") { $allow = $true }
            if ($rel -eq "host\CMakeLists.txt" -and $line -match "_lib MATCHES") { $allow = $true }
            if ($line -match "TripPlannerNetwork" -and $line -match "Qt6::Network") { $allow = $true }
            if ($line -match "tst_artwork_channel" -and $line -match "Qt6::Network") { $allow = $true }
            if ($allow) { continue }
        }
        $netHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())"
    }
}
foreach ($row in $netAllow) {
    if ([string]::IsNullOrWhiteSpace($row.Reason)) {
        $netHits += "allowlist entry has no reason: $($row.Rel)"
    }
    $allowed = Join-Path $RepoRoot $row.Rel
    if (-not (Test-Path $allowed)) {
        $netHits += "allowlist names a file that is gone: $($row.Rel)"
        continue
    }
    $body = Get-Content -Path $allowed -Raw
    if ($body -notmatch [regex]::Escape($row.Token)) {
        $netHits += "allowlist entry no longer needed: $($row.Rel) does not spell $($row.Token)"
    }
}

if ($netHits.Count -gt 0) {
    $netHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "no-network assert"
}
Write-Host "PASS no-network"

# 1d) Qt Multimedia recording stays under client/capture and client/capture-qt
# (K27). Playback of a captured take is MemoriesListRegion.qml and MemoryDetail.qml.
# The CMake files that link Qt6::Multimedia are TripPlannerApp,
# client/capture-qt/CMakeLists.txt and tst_qt_capture_sources.
# Network stays forbidden there.
$mediaHits = @()
$mediaPattern = "QtMultimedia|QMediaRecorder|QAudioInput|Qt6::Multimedia"
foreach ($keelHome in @("kit", "client", "features", "app", "host")) {
    $homePath = Join-Path $RepoRoot $keelHome
    if (-not (Test-Path $homePath)) { continue }
    Get-ChildItem -Path $homePath -Recurse -Include *.cpp,*.h,*.qml,CMakeLists.txt -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/]tests[\\/]' -or $_.Name -eq "CMakeLists.txt"
    } | ForEach-Object {
        $rel = $_.FullName
        if ($rel.StartsWith($RepoRoot)) {
            $rel = $rel.Substring($RepoRoot.Length).TrimStart("\")
        }
        $relFwd = $rel -replace '\\', '/'
        $allow = $false
        if ($relFwd -match '(?i)^client/capture/') { $allow = $true }
        if ($relFwd -match '(?i)^client/capture-qt/') { $allow = $true }
        if ($relFwd -match '(?i)^client/qml/capture/') { $allow = $true }
        # Playback of a captured take. Recording stays under client/capture.
        if ($relFwd -ieq "client/qml/MemoriesScreen.qml") { $allow = $true }
        if ($relFwd -ieq "client/qml/MemoriesListRegion.qml") { $allow = $true }
        if ($relFwd -ieq "client/qml/MemoryDetail.qml") { $allow = $true }
        if ($relFwd -ieq "app/CMakeLists.txt") { $allow = $true }
        if ($relFwd -ieq "client/CMakeLists.txt") { $allow = $true }
        if ($relFwd -ieq "client/tests/CMakeLists.txt") { $allow = $true }
        if ($allow) { return }
        $hits = Select-String -Path $_.FullName -Pattern $mediaPattern
        foreach ($h in $hits) { $mediaHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }
    }
}
if ($mediaHits.Count -gt 0) {
    $mediaHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "multimedia-scope assert"
}
Write-Host "PASS multimedia-scope"

# 1c) Nested event loop is gone (TDD-01 Phase 3 item 15 / C7).
$loopHits = @()
foreach ($keelHome in @("kit", "client", "host", "features", "app")) {
    $homePath = Join-Path $RepoRoot $keelHome
    if (-not (Test-Path $homePath)) { continue }
    Get-ChildItem -Path $homePath -Recurse -Include *.cpp,*.h -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/]tests[\\/]'
    } | ForEach-Object {
        $hits = Select-String -Path $_.FullName -Pattern "QEventLoop"
        foreach ($h in $hits) {
            # The ExcludeUserInputEvents flag is not a nested loop. C7 still
            # fails a QEventLoop object or exec().
            $line = $h.Line
            if ($line -match '#include\s*<QEventLoop>') { continue }
            if ($line -match 'QEventLoop::ExcludeUserInputEvents' -and $line -notmatch 'QEventLoop\s+\w') { continue }
            $loopHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())"
        }
    }
}
if ($loopHits.Count -gt 0) {
    $loopHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "QEventLoop assert"
}
Write-Host "PASS QEventLoop"

# 1f) One owner of colour (TDD 01 6.4.10, gap S6). Colour resolution used to be
# split across the catalogue, two ViewModels, SkinController and Theme.qml, so a
# skin edit had to be chased through five files. kit/SemanticPalette is the one
# table now, and QML asks it for a state rather than deriving a colour of its
# own. Any Qt.rgba / Qt.darker / Qt.lighter / Qt.tint over a shipped screen is
# that split coming back.
$colorHits = @()
$colorRoots = @(
    (Join-Path $RepoRoot "app\qml"),
    (Join-Path $RepoRoot "client\qml"),
    (Join-Path $RepoRoot "features")
)
foreach ($colorRoot in $colorRoots) {
    if (-not (Test-Path $colorRoot)) { continue }
    Get-ChildItem -Path $colorRoot -Recurse -Include *.qml -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/]tests[\\/]'
    } | ForEach-Object {
        $hits = Select-String -Path $_.FullName -Pattern "Qt\.rgba\(|Qt\.darker\(|Qt\.lighter\(|Qt\.tint\("
        foreach ($h in $hits) { $colorHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }
    }
}
if ($colorHits.Count -gt 0) {
    Write-Host "  A screen derived a colour. Add a state to kit/SemanticPalette and ask for it."
    $colorHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "one-colour-owner assert"
}
Write-Host "PASS one-colour-owner"

# 1f2) The other half of the same QML rule (TDD 01 6.4.10, gap S6; defect D-8).
# Step 1f above bans deriving a colour arithmetically. It said nothing about
# picking one of two RAW roles from a state - `nav.dark ? Skin.navy :
# Skin.kraft` - which is the same split, and it shipped on ten live sites while
# step 1g refused byte-for-byte that shape in C++. A screen may still ask a
# condition WHICH STATE it is in; what it may not do is name the token, because
# then the state-to-token map has a second author.
#
# The role list is READ from the catalogue, never copied here, so a sixteenth
# token joins the ban with no edit to this file. Fails closed if the header
# stops parsing.
$rolePath = Join-Path $RepoRoot "kit\SkinCatalogue.h"
$roleMemberPattern = 'QColor\s+([A-Za-z_][A-Za-z0-9_]*)\s*;'
if (-not (Test-Path $rolePath)) {
    Write-Host "  kit\SkinCatalogue.h is missing; the raw-role list has no source."
    Write-Fail "one-colour-owner assert"
}
$rawRoles = @()
foreach ($m in [regex]::Matches((Get-Content -Raw $rolePath), $roleMemberPattern)) {
    $rawRoles += $m.Groups[1].Value
}
if ($rawRoles.Count -lt 10) {
    Write-Host "  read $($rawRoles.Count) raw roles from kit\SkinCatalogue.h; the"
    Write-Host "  member pattern no longer matches SkinTokens."
    Write-Fail "one-colour-owner assert"
}
# Both branches of the conditional, as written. A branch that is a bare
# `Skin.<rawRole>` is the defect; a named state, a number or a geometry value
# is not. A nested ternary is reached at its own question mark, so
# `selected ? (dark ? Skin.navSelectedDark : Skin.navSelected) : ...` is read
# as the two named states it actually picks between.
$stateBranchPattern = '\?\s*(?<a>Skin\.[A-Za-z_][A-Za-z0-9_]*|"[^"]*")\s*:\s*(?<b>Skin\.[A-Za-z_][A-Za-z0-9_]*|"[^"]*")'
$stateHits = @()
foreach ($colorRoot in $colorRoots) {
    if (-not (Test-Path $colorRoot)) { continue }
    Get-ChildItem -Path $colorRoot -Recurse -Include *.qml -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/]tests[\\/]'
    } | ForEach-Object {
        $text = Get-Content -Raw $_.FullName
        if (-not $text) { return }
        # Comments are blanked rather than removed, so a doc comment may state
        # the rule in the words it forbids and the reported line still counts.
        $text = [regex]::Replace($text, '/\*[\s\S]*?\*/',
            { param($c) ($c.Value -replace '[^\r\n]', '') })
        $text = [regex]::Replace($text, '(?m)//.*$', '')
        foreach ($m in [regex]::Matches($text, $stateBranchPattern)) {
            $branches = @($m.Groups['a'].Value, $m.Groups['b'].Value)
            foreach ($branch in $branches) {
                if ($branch -notlike "Skin.*") { continue }
                if ($rawRoles -contains $branch.Substring(5)) {
                    $line = ($text.Substring(0, $m.Index) -split "`n").Count
                    $stateHits += "$($_.FullName):${line}:$($m.Value.Trim())"
                    break
                }
            }
        }
    }
}
if ($stateHits.Count -gt 0) {
    Write-Host "  A screen picked a raw skin role from a state. Name the state in"
    Write-Host "  kit/SemanticPalette.cpp, expose it on SkinController, and read it."
    $stateHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "one-colour-owner assert"
}
Write-Host "PASS one-colour-owner qml-state"

# 1g) The same rule on the C++ side (TDD 01 6.4.10, gap S6). The QML sweep above
# reads .qml only, so a ViewModel that turns a state into a colour with a
# ternary over two raw skin tokens walked straight through it - which is how
# TodayViewModel kept two of its three diary colours after step 3.11 said they
# had moved. kit/SemanticPalette is the one place a state becomes a colour, so
# it is the one file allowed to name a token beside a condition.
$tokenHits = @()
$tokenRoots = @("client", "features", "kit", "app", "host") | ForEach-Object {
    Join-Path $RepoRoot $_
}
# Cited allowlist. A file here must still exist, or the citation has rotted.
$tokenAllow = @(
    # The one owner. Its whole job is to answer with a token.
    "kit\SemanticPalette.cpp"
)
foreach ($allowed in $tokenAllow) {
    if (-not (Test-Path (Join-Path $RepoRoot $allowed))) {
        Write-Host "  allowlisted file is gone: $allowed"
        Write-Fail "one-colour-owner assert"
    }
}
foreach ($tokenRoot in $tokenRoots) {
    if (-not (Test-Path $tokenRoot)) { continue }
    Get-ChildItem -Path $tokenRoot -Recurse -Include *.cpp, *.h -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/](tests|_work|_local|vendor)[\\/]' -and $_.Name -notlike "tst_*"
    } | ForEach-Object {
        $rel = $_.FullName.Substring($RepoRoot.Length).TrimStart("\", "/")
        if ($tokenAllow -contains $rel) { return }
        $hits = Select-String -Path $_.FullName -Pattern "\?\s*(m_)?t(okens)?\.[A-Za-z_][A-Za-z0-9_]*\s*:"
        foreach ($h in $hits) { $tokenHits += "$($h.Path):$($h.LineNumber):$($h.Line.Trim())" }
    }
}
if ($tokenHits.Count -gt 0) {
    Write-Host "  A ViewModel picked a skin token from a state. Name the state in kit/SemanticPalette and ask colorFor() for it."
    $tokenHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "one-colour-owner assert"
}
Write-Host "PASS one-colour-owner cpp"

# 1h) A colour never reaches QML as a function (TDD 01 6.4.10, gap S6). The
# QML engine records a binding's dependencies while it evaluates, and a call
# registers none, so `color: Skin.tabInk(selected, dark)` painted once and then
# went stale: after Ctrl+T the bottom nav kept the previous skin's ink while its
# ground repainted underneath it. The frame's review named this and fixed the
# frame; the nav bar kept the shape until the second review. Expose a colour as
# a NOTIFY property and this cannot happen; there is no exemption, because a
# stale colour is silent on every screen that carries it.
$invokableColorHits = @()
foreach ($tokenRoot in $tokenRoots) {
    if (-not (Test-Path $tokenRoot)) { continue }
    Get-ChildItem -Path $tokenRoot -Recurse -Include *.cpp, *.h -ErrorAction SilentlyContinue | Where-Object {
        $_.FullName -notmatch '[\\/](tests|_work|_local|vendor)[\\/]' -and $_.Name -notlike "tst_*"
    } | ForEach-Object {
        $hits = Select-String -Path $_.FullName -Pattern "Q_INVOKABLE\s+(const\s+)?QColor"
        foreach ($h in $hits) {
            # Comment lines are stripped, as step 1e does, so a header may state
            # the rule in the words it forbids without tripping over itself.
            $line = $h.Line.Trim()
            if ($line.StartsWith("//") -or $line.StartsWith("*") -or $line.StartsWith("/*")) { continue }
            $invokableColorHits += "$($h.Path):$($h.LineNumber):$line"
        }
    }
}
if ($invokableColorHits.Count -gt 0) {
    Write-Host "  A colour reached QML as a function. A binding that calls one records no"
    Write-Host "  dependency on skinChanged and stops repainting on Ctrl+T. Make it a"
    Write-Host "  Q_PROPERTY with NOTIFY skinChanged."
    $invokableColorHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "one-colour-owner assert"
}
Write-Host "PASS one-colour-owner qml-call"

# 1e) Capture monotonic clock (K39). mono_ms must keep counting while the
# device sleeps. Four calls are refused.
#
# QueryUnbiasedInterruptTime is the one that matters most and it was banned
# nowhere until W4 (2026-09-03). Microsoft documents it as counting "only time
# that the system is in the working state - therefore, the interrupt-time count
# is not 'biased' by time the system spends in sleep or hibernation"
# (learn.microsoft.com, windows/win32/sysinfo/interrupt-time). It
# is one word away from the correct QueryInterruptTime and it reads like the
# more neutral of the two, so it is the call a Windows implementer reaches for.
#
# QElapsedTimer and uptimeMillis stop during sleep. GetTickCount64 does NOT
# stop during sleep on Windows - the same Microsoft page says "To retrieve
# elapsed time that accounts for sleep or hibernation, use the GetTickCount or
# GetTickCount64 function" - so it is refused for uniformity and resolution,
# not because it stalls. Do not restore the old reason.
#
# The sweep reaches client/platform as well as client/capture, because
# PlatformServices.cpp is the one file that actually reads the clock and it sat
# outside this guard until W4. Comment lines are stripped, so a doc comment may
# name a forbidden call while a call site may not.
#
# One cited exemption, and it is not a loophole. Until W4 closed (2026-09-06)
# this guard banned a TOKEN where it means to ban a USE: monotonicMs() must
# never be built on a counter that stops during sleep. Written as a bare token
# ban it also forbade the one thing that could ever ANSWER W4 - reading both
# counters in one breath and recording their difference, which is accumulated
# sleep since boot - so the measurement could not be taken inside the app and
# the rungs could only ever be opened by a person with a laptop that had slept.
#
# An entry names one file and the ONE token that file may spell. Every other
# token still fails there, INCLUDING on a line that also spells the allowed one.
# That last word is why the sweep asks for -AllMatches: Select-String without it
# fills Matches with the FIRST hit on the line only, so comparing Matches[0]
# exempted the whole line rather than the one token, and
# `QueryUnbiasedInterruptTime(&w); GetTickCount64();` passed the guard with a
# banned call on it. The exemption is per token, so every match on the line must
# be the allowed one.
#
# Three rot checks follow: an entry whose file is gone fails, an entry whose
# file no longer spells its token fails, and an allowlisted file that defines
# monotonicMs fails - which is the use the ban is actually about.
$monoAllow = @{
    "client/platform/SleepCounters.cpp" = "QueryUnbiasedInterruptTime"
}
$monoHits = @()
$monoDirs = @("capture", "platform")
$monoPattern = "QElapsedTimer|uptimeMillis|GetTickCount64|QueryUnbiasedInterruptTime"
foreach ($d in $monoDirs) {
    $monoDir = Join-Path $ClientRoot $d
    if (-not (Test-Path $monoDir)) { continue }
    Get-ChildItem -Path $monoDir -Recurse -Include *.cpp,*.h -ErrorAction SilentlyContinue | ForEach-Object {
        $rel = ($_.FullName.Substring($RepoRoot.Length).TrimStart("\", "/") -replace "\\", "/")
        $hits = Select-String -Path $_.FullName -Pattern $monoPattern -AllMatches
        foreach ($h in $hits) {
            $line = $h.Line.Trim()
            if ($line.StartsWith("//") -or $line.StartsWith("*") -or $line.StartsWith("/*")) { continue }
            $banned = @($h.Matches | ForEach-Object { $_.Value } |
                Where-Object { -not ($monoAllow.ContainsKey($rel) -and $_ -eq $monoAllow[$rel]) })
            if ($banned.Count -eq 0) { continue }
            $monoHits += "$($h.Path):$($h.LineNumber):$($banned -join ',' ):$line"
        }
    }
}
foreach ($rel in $monoAllow.Keys) {
    $allowed = Join-Path $RepoRoot $rel
    if (-not (Test-Path $allowed)) {
        $monoHits += "allowlist names a file that is gone: $rel"
        continue
    }
    $body = Get-Content -Path $allowed -Raw
    if ($body -notmatch [regex]::Escape($monoAllow[$rel])) {
        $monoHits += "allowlist entry no longer needed: $rel does not spell $($monoAllow[$rel])"
    }
    if ($body -match "monotonicMs") {
        $monoHits += "an exempt file must not implement the monotonic clock: $rel"
    }
}
if ($monoHits.Count -gt 0) {
    $monoHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "capture-monotonic assert"
}
Write-Host "PASS capture-monotonic"

# 1k) Capture kind-table check (seam spec 3.2, drafts PR 2). The shared spine
# in CaptureSession.cpp must not gain NEW raw kind == legs. The blessed set is
# the post-PR-2 inventory: L4 (voice post-commit transcript) and L10 (the
# deliberate photo-only saving-dismiss), each marked with a seam-inventory
# comment on the leg line itself; L1-folded is accepted as a marker token
# should a folded stall-wording leg ever leave a residual compare. Any other
# raw kind compare on the spine - marked or unmarked - fails closed. Per seam
# spec 3.2 a new undeclared kind branch is a defect: add a CaptureKindTable
# row or amend the inventory by wave amend first. ASCII ONLY in this file.
$spinePath = Join-Path $RepoRoot "client\capture\CaptureSession.cpp"
if (-not (Test-Path $spinePath)) {
    Write-Host "  client\capture\CaptureSession.cpp is missing"
    Write-Fail "capture-kind-table"
}
$blessedMarkers = @("seam-inventory L4", "seam-inventory L10", "seam-inventory L1-folded")
$kindPattern = '(kind|Kind)\s*==\s*k(Voice|Photo|Video)\b|k(Voice|Photo|Video)\b\s*==\s*(kind|Kind)\b'
$kindHits = @()
$spineLines = Get-Content $spinePath
for ($i = 0; $i -lt $spineLines.Count; $i++) {
    $line = $spineLines[$i]
    $blessed = $false
    foreach ($b in $blessedMarkers) { if ($line.Contains($b)) { $blessed = $true; break } }
    if ($blessed) { continue }
    $code = $line -replace '//.*$', ''
    if ($code -match $kindPattern) {
        $kindHits += ("{0}: {1}" -f ($i + 1), $line.Trim())
    }
}
if ($kindHits.Count -gt 0) {
    Write-Host "  New raw kind == on the CaptureSession spine outside the"
    Write-Host "  seam-inventory blessed set (L4 / L10 / L1-folded)."
    $kindHits | ForEach-Object { Write-Host "  $_" }
    Write-Fail "capture-kind-table"
}
Write-Host "PASS capture-kind-table"

# 1a) Module path pin unit test. It runs in its own process and contaminates its
# own PSModulePath before pinning, so it reproduces the fault for real rather
# than inheriting the value this script has already pinned.
$pinTest = Join-Path $ClientTools "tst_module_path_pin.ps1"
if (-not (Test-Path $pinTest)) { Write-Fail "missing tst_module_path_pin.ps1" }
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $pinTest }
if ($LASTEXITCODE -ne 0) { Write-Fail "module-path-pin" }

# A QML file registered from outside its module directory makes qmlcachegen
# emit an output path that contains "..". ninja then fails at mkdir.
$qmlCacheTest = Join-Path $ClientTools "tst_qmlcache_paths.ps1"
if (-not (Test-Path $qmlCacheTest)) { Write-Fail "missing tst_qmlcache_paths.ps1" }
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $qmlCacheTest }
if ($LASTEXITCODE -ne 0) { Write-Fail "qmlcache-paths" }

# 1b) Artwork channel env loader. Isolated; does not read User env.
$envTest = Join-Path $ClientTools "tst_artwork_channel_env.ps1"
if (-not (Test-Path $envTest)) { Write-Fail "missing tst_artwork_channel_env.ps1" }
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $envTest }
if ($LASTEXITCODE -ne 0) { Write-Fail "artwork-channel-env" }

# 1c) Build-tree resolution. One home for "which TripPlannerApp.exe", and a
# structural check that every consumer is on it. A second copy is what let the
# Start Menu tile sit on a 2026-08-26 binary while this gate printed PASS.
$exePathTest = Join-Path $ClientTools "tst_app_exe_path.ps1"
if (-not (Test-Path $exePathTest)) { Write-Fail "missing tst_app_exe_path.ps1" }
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $exePathTest }
if ($LASTEXITCODE -ne 0) { Write-Fail "app-exe-path" }

