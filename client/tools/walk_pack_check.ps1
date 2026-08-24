# Walk pack gate (walk minutes as pipeline output) - verify-ui.ps1 step 2d.
#
# ASCII ONLY, same reason as verify-ui.ps1: Windows PowerShell 5.1 reads a
# BOM-less file as ANSI, so a UTF-8 em dash decodes to a curly quote that
# terminates a string early and breaks parsing.
#
# WHAT THIS GATE IS FOR
# ---------------------
# The nine ports that ship today are hand estimates. They are allowed to ship,
# and they are NOT allowed to ship silently: every walk pack under
# client/assets/leaveby must say which half of the tree produced it. `source` is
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
param(
    [string]$Dir = "",
    [string]$CMakePath = "",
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
    $canonical = '{"basis":"' + (ConvertTo-JsonStringBody ([string]$entry.basis)) +
        '","port_agent":"' + (ConvertTo-JsonStringBody ([string]$entry.port_agent)) +
        '","taxi_min":' + [string][int]$entry.taxi_min +
        ',"walk_min":' + [string][int]$entry.walk_min + '}'
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($canonical)
    return (-join ($sha.ComputeHash($bytes) | ForEach-Object { $_.ToString("x2") }))
}

function Test-HasProperty($object, [string]$name) {
    if ($null -eq $object) { return $false }
    return @($object.PSObject.Properties.Name) -contains $name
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
    } elseif ($LEGAL_SOURCES -notcontains $pack.source) {
        $failures += "$name source is '$($pack.source)', not placeholder or pipeline"
    }
    $isPipeline = (Test-HasProperty $pack "source") -and ($pack.source -eq "pipeline")

    if (-not (Test-HasProperty $pack "by_port")) {
        $failures += "$name has no by_port table"
        return $failures
    }
    foreach ($port in @($pack.by_port.PSObject.Properties.Name)) {
        $entry = $pack.by_port.$port
        if (-not (Test-Minutes $entry.walk_min)) {
            $failures += "$name ${port}: walk_min is not a whole number of minutes"
        }
        if (-not (Test-Minutes $entry.taxi_min)) {
            $failures += "$name ${port}: taxi_min is not a whole number of minutes"
        }
        if (-not (Test-HasProperty $entry "basis")) {
            $failures += "$name ${port}: no basis field; provenance is not optional"
        }
        foreach ($field in @("basis", "port_agent")) {
            if ((Test-HasProperty $entry $field) -and -not (Test-HashSafe ([string]$entry.$field))) {
                $failures += "$name ${port}: $field holds a control character"
            }
        }
        if (-not (Test-HashSafe $port)) {
            $failures += "$name ${port}: the port name holds a control character"
        }
        if (-not $isPipeline) { continue }
        if ([string]::IsNullOrEmpty([string]$entry.basis)) {
            $failures += "$name ${port}: a pipeline entry with an empty basis is not provenance"
        }
        if (-not (Test-HasProperty $entry "sha256") -or [string]::IsNullOrEmpty([string]$entry.sha256)) {
            $failures += "$name ${port}: a pipeline entry carries no sha256"
            continue
        }
        if ((Test-Minutes $entry.walk_min) -and (Test-Minutes $entry.taxi_min)) {
            $want = Get-WalkEntryHash $entry
            if ($want -ne ([string]$entry.sha256).ToLowerInvariant()) {
                $failures += "$name ${port}: sha256 does not match the canonical payload"
            }
        }
    }
    if ($cmakeText -ne "" -and $cmakeText -notlike ("*assets/leaveby/" + $name + "*")) {
        $failures += "$name is not in qt_add_qml_module RESOURCES"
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
foreach ($f in $all) { Write-Host "FAIL walk-pack $f" }
if ($all.Count -gt 0) { exit 1 }
Write-Host ("PASS walk-pack " + $packs.Count + " file(s)")
exit 0
