# Rejection cases for walk_pack_check.ps1. verify-ui step 2d runs this first.
#
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a
# UTF-8 em dash decodes to a curly quote that terminates a string early.
#
# Dot-sources the checker for its functions. The checker skips its entry
# point when it is dot-sourced, so this process is the one that exits.
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "walk_pack_check.ps1")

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

$problems = @(Invoke-SelfTest)
foreach ($p in $problems) { Write-Host "FAIL walk-pack-selftest $p" }
if ($problems.Count -gt 0) { exit 1 }
Write-Host "PASS walk-pack-selftest"
exit 0
