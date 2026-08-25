# Walk pack gate (walk minutes as pipeline output) - verify-ui.ps1 step 2d.
#
# ASCII ONLY, same reason as verify-ui.ps1: Windows PowerShell 5.1 reads a
# BOM-less file as ANSI, so a UTF-8 em dash decodes to a curly quote that
# terminates a string early and breaks parsing.
#
# WHAT THIS GATE IS FOR
# ---------------------
# The nine ports that ship today are pipeline output, and the hand estimates
# they replaced are deleted. Neither is allowed to ship silently: every walk
# pack under client/assets/leaveby must say which half of the tree produced it,
# and a hand estimate re-entering would have to claim so. `source` is
# required and must be exactly "placeholder" or "pipeline", so a file claiming
# neither fails rather than passing as either - a missing claim is the one
# reading that would let a hand edit re-enter through the front door.
#
# On a "pipeline" file the per-port sha256 is checked in both directions: it
# must be present, and it must equal the hash of the canonical payload. The
# canonical string is written by tools/export-walk-bundle-lib.mjs
# (canonicalPayload) as hash_lib.stableStringify over
# {basis, port_agent, taxi_min, walk_min} - keys sorted, no whitespace.
#
# Nothing structural ties the escaper below to JSON.stringify; they are two
# implementations of one rule, so the -SelfTest cases pin the PowerShell side
# against a hash NODE computed, over a street name with a cedilla in it - the
# answer the live model gave for Palma. If either side drifts, that case fails.
# Accented letters are legal on purpose: an exporter that transliterated them
# would be rewriting the provider's own words. Control characters are not, and
# the exporter refuses the same set (isHashSafe).
#
# -SelfTest runs the checker against synthetic packs in a temp directory. A gate
# whose rejections are never exercised is a gate nobody has seen work; these
# cases are the error and boundary half of this seam.
#
# COVERAGE (-TripPath)
# -------------------
# The per-file rules above say a shipped row is well formed. They say nothing
# about a port call with NO row, which is the failure that actually strands
# someone: the leave-by for that day is simply blank. So a second pass reads the
# itinerary, takes every day whose kind is "port", and requires walk_manifest.json
# - the one path LeaveByWalkPack::shipped() opens - to carry a row for each, with
# source "pipeline" and a non-empty basis.
#
# The port set is READ, never counted. Nothing here says nine. A tenth port call
# added to the trip fails this gate on its missing row; a gate that compared a
# count would have passed it the moment the manifest also grew by one row, for
# some other port.
#
# Names are compared ORDINALLY, because the client compares them that way and
# PowerShell does not (see Get-PropertyEntry). This half reads the DESIGN
# FIXTURE, which is the itinerary the look-lock screen paints. The live screen
# keys the pack on the server's days.port_name, and that itinerary is covered on
# the server side, in tests/walk/export.test.js - one gate each, because the two
# itineraries are two files and either can grow a port call the other has not.
param(
    [string]$Dir = "",
    [string]$CMakePath = "",
    [string]$TripPath = "",
    [switch]$SelfTest
)

$ErrorActionPreference = "Stop"

$LEGAL_SOURCES = @("placeholder", "pipeline")

function ConvertTo-JsonStringBody([string]$text) {
    # Matches JSON.stringify for printable ASCII, which is all the exporter
    # allows into a hashed field.
    return $text.Replace("\", "\\").Replace('"', '\"')
}

function Get-WalkEntryHash($entry) {
    # Read ordinally: the exporter writes these four names in lower case and
    # hashes exactly them, so a differently-cased key is a different field.
    $canonical = '{"basis":"' + (ConvertTo-JsonStringBody ([string](Get-PropertyValue $entry "basis"))) +
        '","port_agent":"' + (ConvertTo-JsonStringBody ([string](Get-PropertyValue $entry "port_agent"))) +
        '","taxi_min":' + [string][int](Get-PropertyValue $entry "taxi_min") +
        ',"walk_min":' + [string][int](Get-PropertyValue $entry "walk_min") + '}'
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($canonical)
    return (-join ($sha.ComputeHash($bytes) | ForEach-Object { $_.ToString("x2") }))
}

# Property lookup, ORDINAL.
#
# PowerShell compares strings case-insensitively by default - `-contains`, `-eq`
# and `.$name` property access alike - and the client does not.
# LeaveByWalkPack::lookup keys a QHash<QString, WalkPackEntry> on the port name,
# so a by_port row stamped "HALIFAX" answers nothing for the port call
# "Halifax": hit is false and that day's leave-by paints nothing at all. A gate
# that matched loosely would pass exactly the manifest the app cannot read, and
# by_port keys are live data - they are stamped from the walks row's port_name,
# so a casing change on a day row reaches the manifest.
function Get-PropertyEntry($object, [string]$name) {
    if ($null -eq $object) { return $null }
    foreach ($prop in $object.PSObject.Properties) {
        if ([string]::Equals($prop.Name, $name, [StringComparison]::Ordinal)) { return $prop }
    }
    return $null
}

function Test-HasProperty($object, [string]$name) {
    return $null -ne (Get-PropertyEntry $object $name)
}

function Get-PropertyValue($object, [string]$name) {
    $prop = Get-PropertyEntry $object $name
    if ($null -eq $prop) { return $null }
    return $prop.Value
}

# No control characters. An accented letter is fine: JSON.stringify leaves it
# literal, and UTF-8 bytes are UTF-8 bytes on both sides, so the escaper above
# and the exporter's canonicalPayload agree on it. A control character is where
# they would part company - JSON.stringify escapes it, this escaper would not -
# and nothing in a route description needs one. The exporter refuses the same
# set (isHashSafe in tools/export-walk-bundle-lib.mjs).
function Test-HashSafe([string]$text) {
    foreach ($ch in $text.ToCharArray()) {
        $code = [int][char]$ch
        if ($code -lt 32 -or $code -eq 127) { return $false }
    }
    return $true
}

# A whole, non-negative count of minutes. A quoted number is not one: the client
# refuses it outright (LeaveByWalkPack::duration answers -1), so a pack carrying
# one would ship an entry the app then drops.
function Test-Minutes($value) {
    if ($null -eq $value) { return $false }
    if ($value -is [string]) { return $false }
    if ($value -is [bool]) { return $false }
    $d = [double]$value
    if ([double]::IsNaN($d) -or [double]::IsInfinity($d)) { return $false }
    if ($d -lt 0) { return $false }
    return ($d -eq [math]::Floor($d))
}

function Test-WalkPackFile([string]$path, [string]$cmakeText) {
    $failures = @()
    $name = Split-Path -Leaf $path
    $pack = $null
    try {
        $pack = Get-Content $path -Raw -Encoding UTF8 | ConvertFrom-Json
    } catch {
        return @("$name is not readable JSON")
    }
    if ($null -eq $pack) { return @("$name is not a walk pack object") }

    if (-not (Test-HasProperty $pack "source")) {
        $failures += "$name has no source; a walk pack must claim placeholder or pipeline"
    } elseif ($pack.source -isnot [string]) {
        $failures += "$name source is not a string"
    } elseif ($LEGAL_SOURCES -cnotcontains $pack.source) {
        $failures += "$name source is '$($pack.source)', not placeholder or pipeline"
    }
    $isPipeline = ([string](Get-PropertyValue $pack "source")) -ceq "pipeline"

    if (-not (Test-HasProperty $pack "by_port")) {
        $failures += "$name has no by_port table"
        return $failures
    }
    $byPort = Get-PropertyValue $pack "by_port"
    foreach ($port in @($byPort.PSObject.Properties.Name)) {
        $entry = Get-PropertyValue $byPort $port
        $walkMin = Get-PropertyValue $entry "walk_min"
        $taxiMin = Get-PropertyValue $entry "taxi_min"
        $basis = Get-PropertyValue $entry "basis"
        $sha = Get-PropertyValue $entry "sha256"
        if (-not (Test-Minutes $walkMin)) {
            $failures += "$name ${port}: walk_min is not a whole number of minutes"
        }
        if (-not (Test-Minutes $taxiMin)) {
            $failures += "$name ${port}: taxi_min is not a whole number of minutes"
        }
        if (-not (Test-HasProperty $entry "basis")) {
            $failures += "$name ${port}: no basis field; provenance is not optional"
        }
        foreach ($field in @("basis", "port_agent")) {
            if ((Test-HasProperty $entry $field) -and
                -not (Test-HashSafe ([string](Get-PropertyValue $entry $field)))) {
                $failures += "$name ${port}: $field holds a control character"
            }
        }
        if (-not (Test-HashSafe $port)) {
            $failures += "$name ${port}: the port name holds a control character"
        }
        if (-not $isPipeline) { continue }
        if ([string]::IsNullOrEmpty([string]$basis)) {
            $failures += "$name ${port}: a pipeline entry with an empty basis is not provenance"
        }
        if (-not (Test-HasProperty $entry "sha256") -or [string]::IsNullOrEmpty([string]$sha)) {
            $failures += "$name ${port}: a pipeline entry carries no sha256"
            continue
        }
        if ((Test-Minutes $walkMin) -and (Test-Minutes $taxiMin)) {
            $want = Get-WalkEntryHash $entry
            if ($want -ne ([string]$sha).ToLowerInvariant()) {
                $failures += "$name ${port}: sha256 does not match the canonical payload"
            }
        }
    }
    if ($cmakeText -ne "" -and $cmakeText -notlike ("*assets/leaveby/" + $name + "*")) {
        $failures += "$name is not in qt_add_qml_module RESOURCES"
    }
    return $failures
}

# The file the client actually opens. LeaveByWalkPack::shipped() reads exactly
# this qrc name, so coverage is asserted against it rather than against whatever
# else happens to sit in the directory.
$SHIPPED_MANIFEST = "walk_manifest.json"

# Every port call the itinerary has, named the way the client names it.
# dayRowFrom (client/src/data/ITripRepository.h) splits portTitle at the first
# comma and keys the pack on the left half, so this does the same - a second
# derivation here would let the gate look for names the app never asks for.
function Get-TripPortNames([string]$path) {
    $trip = Get-Content $path -Raw -Encoding UTF8 | ConvertFrom-Json
    $names = @()
    foreach ($day in @($trip.days)) {
        if ([string]$day.dayKind -ne "port") { continue }
        $title = [string]$day.portTitle
        $comma = $title.IndexOf(",")
        if ($comma -lt 0) { $names += $title } else { $names += $title.Substring(0, $comma) }
    }
    return $names
}

function Test-WalkCoverage([string]$dir, [string]$tripPath) {
    $failures = @()
    $manifestPath = Join-Path $dir $SHIPPED_MANIFEST
    if (-not (Test-Path $manifestPath)) {
        return @("$SHIPPED_MANIFEST does not ship; that is the one path the client opens")
    }
    $pack = $null
    try {
        $pack = Get-Content $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
    } catch {
        return @("$SHIPPED_MANIFEST is not readable JSON")
    }
    if ($null -eq $pack) { return @("$SHIPPED_MANIFEST is not a walk pack object") }
    if (([string](Get-PropertyValue $pack "source")) -cne "pipeline") {
        $failures += "$SHIPPED_MANIFEST is not a pipeline export; hand estimates may not ship"
    }
    if (-not (Test-HasProperty $pack "by_port")) {
        return $failures + @("$SHIPPED_MANIFEST has no by_port table to cover anything with")
    }
    $byPort = Get-PropertyValue $pack "by_port"
    $ports = @()
    try {
        $ports = @(Get-TripPortNames $tripPath)
    } catch {
        return $failures + @("the itinerary at '$tripPath' is not readable JSON")
    }
    # Fail closed on an empty port set: a sweep over nothing is not coverage.
    if ($ports.Count -lt 1) {
        return $failures + @("no port call was read from '$tripPath', so coverage proved nothing")
    }
    foreach ($port in $ports) {
        if (-not (Test-HasProperty $byPort $port)) {
            $failures += "$SHIPPED_MANIFEST has no row for the port call '$port'"
            continue
        }
        $entry = Get-PropertyValue $byPort $port
        if ([string]::IsNullOrEmpty([string](Get-PropertyValue $entry "basis"))) {
            $failures += "$SHIPPED_MANIFEST ${port}: ships with an empty basis"
        }
    }
    return $failures
}

function New-SelfTestPack([string]$dir, [string]$fileName, [string]$body) {
    $path = Join-Path $dir $fileName
    # UTF-8 without a BOM, the encoding the exporter writes and Get-Content
    # -Encoding UTF8 reads. Set-Content -Encoding ASCII would turn the accented
    # case below into question marks and the hash pin would pass for the wrong
    # reason.
    [IO.File]::WriteAllText($path, $body, (New-Object System.Text.UTF8Encoding($false)))
    return $path
}

# One accented street name, built from a char code so THIS FILE stays ASCII.
# "Passeig des Born to Placa Major" with a cedilla - the answer the live model
# actually gave for Palma.
function Get-SelfTestAccentedBasis {
    return "Passeig des Born to Pla" + [char]0x00E7 + "a Major"
}

# The coverage half's own rejection cases. Same reason as the cases above: a
# gate nobody has watched reject anything is a gate nobody has seen work.
function Invoke-CoverageSelfTest([string]$root) {
    $problems = @()
    $dir = Join-Path $root "coverage"
    New-Item -ItemType Directory -Path $dir -Force | Out-Null
    $tripTwoPorts = '{"days":[{"dayKind":"embark","portTitle":"New York, USA"},' +
        '{"dayKind":"sea","portTitle":"Atlantic"},' +
        '{"dayKind":"port","portTitle":"Halifax, Canada"},' +
        '{"dayKind":"port","portTitle":"Sydney NS, Canada"}]}'
    $tripNoPorts = '{"days":[{"dayKind":"sea","portTitle":"Atlantic"}]}'
    $rowHalifax = '"Halifax":{"walk_min":17,"taxi_min":8,"basis":"pier to Barrington"}'
    $rowSydney = '"Sydney NS":{"walk_min":8,"taxi_min":6,"basis":"pavilion to Charlotte"}'
    $bothRows = '{"source":"pipeline","by_port":{' + $rowHalifax + ',' + $rowSydney + '}}'
    $cases = @(
        @{ name = "both port calls covered passes";
           trip = $tripTwoPorts; pack = $bothRows; expect = 0; match = "" },
        @{ name = "a port call with no row fails, naming the port";
           trip = $tripTwoPorts;
           pack = '{"source":"pipeline","by_port":{' + $rowHalifax + '}}';
           expect = 1; match = "no row for the port call 'Sydney NS'" },
        @{ name = "a covered port with an empty basis fails";
           trip = $tripTwoPorts;
           pack = '{"source":"pipeline","by_port":{' + $rowHalifax +
               ',"Sydney NS":{"walk_min":8,"taxi_min":6,"basis":""}}}';
           expect = 1; match = "ships with an empty basis" },
        @{ name = "a placeholder manifest fails however complete it is";
           trip = $tripTwoPorts;
           pack = '{"source":"placeholder","by_port":{' + $rowHalifax + ',' + $rowSydney + '}}';
           expect = 1; match = "is not a pipeline export" },
        @{ name = "no by_port table at all fails";
           trip = $tripTwoPorts; pack = '{"source":"pipeline"}';
           expect = 1; match = "no by_port table" },
        @{ name = "an itinerary with no port call fails rather than passing vacuously";
           trip = $tripNoPorts; pack = $bothRows; expect = 1; match = "coverage proved nothing" },
        @{ name = "an unreadable itinerary fails rather than throwing";
           trip = "{ not json"; pack = $bothRows; expect = 1; match = "is not readable JSON" },
        @{ name = "an unreadable manifest fails rather than throwing";
           trip = $tripTwoPorts; pack = "{ not json"; expect = 1; match = "not readable JSON" },
        # The client keys a QHash<QString, WalkPackEntry> on the port name
        # (LeaveByWalkPack::lookup), and QHash is case-sensitive: "HALIFAX"
        # answers nothing for "Halifax", so that day paints no leave-by at all.
        # PowerShell's -contains and its `.$name` property access are both
        # case-INsensitive, so a gate written the obvious way passes exactly the
        # manifest the app cannot read.
        @{ name = "a row whose case does not match the port call fails";
           trip = $tripTwoPorts;
           pack = '{"source":"pipeline","by_port":{"HALIFAX":{"walk_min":17,"taxi_min":8,"basis":"pier to Barrington"},' +
               $rowSydney + '}}';
           expect = 1; match = "no row for the port call 'Halifax'" },
        # Same rule one level up: `source` is read by the client as an exact
        # string, so a manifest claiming "Pipeline" is not a pipeline export.
        @{ name = "a source that matches only case-insensitively is not a pipeline export";
           trip = $tripTwoPorts;
           pack = '{"source":"Pipeline","by_port":{' + $rowHalifax + ',' + $rowSydney + '}}';
           expect = 1; match = "is not a pipeline export" }
    )
    foreach ($case in $cases) {
        New-SelfTestPack $dir $SHIPPED_MANIFEST $case.pack | Out-Null
        $tripPath = New-SelfTestPack $dir "trip.json" $case.trip
        $got = @(Test-WalkCoverage $dir $tripPath)
        if ($got.Count -ne $case.expect) {
            $problems += ("coverage selftest '" + $case.name + "': expected " + $case.expect +
                " failure(s), got " + $got.Count + " [" + ($got -join " | ") + "]")
            continue
        }
        if ($case.match -ne "" -and ($got -join " | ") -notlike ("*" + $case.match + "*")) {
            $problems += ("coverage selftest '" + $case.name + "': no failure said '" +
                $case.match + "' [" + ($got -join " | ") + "]")
        }
    }
    # The missing-manifest case needs an empty directory of its own.
    $bare = Join-Path $root "coverage-bare"
    New-Item -ItemType Directory -Path $bare -Force | Out-Null
    $tripPath = New-SelfTestPack $bare "trip.json" $tripTwoPorts
    $got = @(Test-WalkCoverage $bare $tripPath)
    if ($got.Count -ne 1 -or ($got -join " | ") -notlike "*does not ship*") {
        $problems += ("coverage selftest 'a missing manifest fails closed': got [" +
            ($got -join " | ") + "]")
    }
    return $problems
}

function Invoke-SelfTest {
    $problems = @()
    $tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("tp-walk-gate-" + [guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Path $tmp | Out-Null
    try {
        $good = '{"source":"placeholder","by_port":{"Halifax":{"walk_min":18,"taxi_min":8,"port_agent":"","basis":""}}}'
        $cmake = "assets/leaveby/case.json"
        $cases = @(
            @{ name = "a placeholder with an empty basis passes";
               body = $good; expect = 0; match = "" },
            @{ name = "no source at all fails";
               body = '{"by_port":{"Halifax":{"walk_min":18,"taxi_min":8,"basis":""}}}';
               expect = 1; match = "has no source" },
            @{ name = "a source that is neither word fails";
               body = '{"source":"handmade","by_port":{"Halifax":{"walk_min":18,"taxi_min":8,"basis":""}}}';
               expect = 1; match = "not placeholder or pipeline" },
            @{ name = "a populated entry with no walk_min fails";
               body = '{"source":"placeholder","by_port":{"Halifax":{"taxi_min":8,"basis":""}}}';
               expect = 1; match = "walk_min is not a whole number" },
            @{ name = "a quoted minute count fails";
               body = '{"source":"placeholder","by_port":{"Halifax":{"walk_min":"18","taxi_min":8,"basis":""}}}';
               expect = 1; match = "walk_min is not a whole number" },
            @{ name = "an entry with no basis field fails";
               body = '{"source":"placeholder","by_port":{"Halifax":{"walk_min":18,"taxi_min":8}}}';
               expect = 1; match = "no basis field" },
            @{ name = "a pipeline entry with an empty basis fails";
               body = '{"source":"pipeline","by_port":{"Halifax":{"walk_min":18,"taxi_min":8,"port_agent":"","basis":"","sha256":"x"}}}';
               expect = 2; match = "empty basis" },
            @{ name = "a pipeline entry with a wrong sha256 fails, naming the port";
               body = '{"source":"pipeline","by_port":{"Halifax":{"walk_min":18,"taxi_min":8,"port_agent":"","basis":"pier road to the town centre","sha256":"0000"}}}';
               expect = 1; match = "Halifax: sha256 does not match" },
            @{ name = "a pipeline entry with the right sha256 passes";
               body = '{"source":"pipeline","by_port":{"Halifax":{"walk_min":18,"taxi_min":8,"port_agent":"","basis":"pier road to the town centre","sha256":"' +
                   (Get-WalkEntryHash ([pscustomobject]@{ basis = "pier road to the town centre"; port_agent = ""; taxi_min = 8; walk_min = 18 })) +
                   '"}}}';
               expect = 0; match = "" },
            @{ name = "an accented basis passes and hashes to the value node computed";
               body = '{"source":"pipeline","by_port":{"Palma de Mallorca":{"walk_min":18,"taxi_min":8,"port_agent":"","basis":"' +
                   (Get-SelfTestAccentedBasis) +
                   '","sha256":"a0129470b80c8e5aa6963598e7a910324e7278c5c5e38543f99392dfbc25238e"}}}';
               expect = 0; match = "" },
            @{ name = "a tab in the basis fails";
               body = '{"source":"placeholder","by_port":{"Halifax":{"walk_min":18,"taxi_min":8,"basis":"pier road\tto the centre"}}}';
               expect = 1; match = "basis holds a control character" },
            @{ name = "a file no RESOURCES line names fails";
               body = $good; expect = 1; match = "not in qt_add_qml_module RESOURCES"; cmake = "assets/leaveby/other.json" },
            @{ name = "an unparseable pack fails rather than throwing";
               body = "{ not json"; expect = 1; match = "not readable JSON" }
        )
        foreach ($case in $cases) {
            $path = New-SelfTestPack $tmp "case.json" $case.body
            $useCmake = $cmake
            if ($case.ContainsKey("cmake")) { $useCmake = $case.cmake }
            $got = @(Test-WalkPackFile $path $useCmake)
            if ($got.Count -ne $case.expect) {
                $problems += ("selftest '" + $case.name + "': expected " + $case.expect +
                    " failure(s), got " + $got.Count + " [" + ($got -join " | ") + "]")
                continue
            }
            if ($case.match -ne "" -and ($got -join " | ") -notlike ("*" + $case.match + "*")) {
                $problems += ("selftest '" + $case.name + "': no failure said '" + $case.match +
                    "' [" + ($got -join " | ") + "]")
            }
        }
        $problems += @(Invoke-CoverageSelfTest $tmp)
    } finally {
        Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
    }
    return $problems
}

if ($SelfTest) {
    $problems = @(Invoke-SelfTest)
    foreach ($p in $problems) { Write-Host "FAIL walk-pack-selftest $p" }
    if ($problems.Count -gt 0) { exit 1 }
    Write-Host "PASS walk-pack-selftest"
    exit 0
}

if ($Dir -eq "" -or -not (Test-Path $Dir)) {
    Write-Host "FAIL walk-pack no leave-by asset directory at '$Dir'"
    exit 1
}
$cmakeText = ""
if ($CMakePath -ne "") { $cmakeText = Get-Content $CMakePath -Raw }
$packs = @(Get-ChildItem $Dir -Filter "*.json" -File)
if ($packs.Count -lt 1) {
    Write-Host "FAIL walk-pack no walk pack ships in $Dir"
    exit 1
}
$all = @()
foreach ($pack in $packs) { $all += @(Test-WalkPackFile $pack.FullName $cmakeText) }
$covered = 0
if ($TripPath -ne "") {
    if (-not (Test-Path $TripPath)) {
        $all += "no itinerary at '$TripPath' to read the port calls from"
    } else {
        $all += @(Test-WalkCoverage $Dir $TripPath)
        try { $covered = @(Get-TripPortNames $TripPath).Count } catch { $covered = 0 }
    }
}
foreach ($f in $all) { Write-Host "FAIL walk-pack $f" }
if ($all.Count -gt 0) { exit 1 }
Write-Host ("PASS walk-pack " + $packs.Count + " file(s)  " + $covered + " port call(s) covered")
exit 0
