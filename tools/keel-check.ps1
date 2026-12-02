# Layer 2 for Keel. Product knobs live in tools/keel-gate.json. See docs/keel.md.
#requires -Version 7
[CmdletBinding()]
param(
    [string]$RepoRoot = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Fail([string]$Illegal, [string]$Legal) {
    [Console]::Error.WriteLine("Illegal structure: $Illegal")
    [Console]::Error.WriteLine("Legal path: $Legal")
    exit 1
}

function RequireNonEmptyLeaf([string]$Path, [string]$Rel, [string]$Legal) {
    try {
        if (-not (Test-Path -LiteralPath $Path)) {
            Fail "$Rel is missing" $Legal
        }
        $item = Get-Item -LiteralPath $Path -Force
    } catch {
        Fail "$Rel could not be read" $Legal
    }
    if ($item.PSIsContainer) {
        Fail "$Rel is a directory" $Legal
    }
    try {
        $text = Get-Content -LiteralPath $Path -Raw
    } catch {
        Fail "$Rel could not be read" $Legal
    }
    if ([string]::IsNullOrWhiteSpace($text)) {
        Fail "$Rel is empty" $Legal
    }
    return $text
}

function Normalize-RepoRel([string]$Rel, [string]$Kind, [string]$Legal) {
    $t = $Rel.Trim()
    if ($t.IndexOf([char]0) -ge 0) {
        Fail "$Kind contains a NUL" $Legal
    }
    $rooted = $false
    try {
        $rooted = [System.IO.Path]::IsPathRooted(($t -replace "/", "\"))
    } catch {
        Fail "$Kind is not a relative path" $Legal
    }
    if ($rooted) {
        Fail "$Kind is not a relative path" $Legal
    }
    $kept = [System.Collections.Generic.List[string]]::new()
    foreach ($part in @(($t -replace "\\", "/").Trim("/") -split "/")) {
        if ($part -eq "" -or $part -eq ".") { continue }
        if ($part -eq "..") {
            Fail "$Kind escapes the repo" $Legal
        }
        $kept.Add($part)
    }
    if ($kept.Count -eq 0) {
        Fail "$Kind is empty" $Legal
    }
    return ($kept -join "/")
}

function RepoRel([string]$Full) {
    $prefix = $RepoRoot.TrimEnd("\", "/")
    $ok = $Full.Length -ge $prefix.Length -and $Full.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)
    if ($ok -and $Full.Length -gt $prefix.Length) {
        $sep = $Full[$prefix.Length]
        $ok = ($sep -eq [char]"\" -or $sep -eq [char]"/")
    }
    if (-not $ok) {
        Fail "path is outside the repo" "feature_root and gate_file must stay under the product root"
    }
    return ($Full.Substring($prefix.Length).TrimStart("\", "/") -replace "\\", "/")
}

function Strip-HashComments([string]$Text) {
    $noBracket = [regex]::Replace($Text, "(?s)#\[(=*)\[.*?\]\1\]", "`n")
    return (($noBracket -split "`r?`n") | ForEach-Object {
        $line = $_
        $hash = $line.IndexOf("#")
        if ($hash -ge 0) { $line = $line.Substring(0, $hash) }
        $line
    }) -join "`n"
}

function Test-KeelFeatureGlobJoin([string]$Live, [string]$FeatureRoot) {
    $fr = [regex]::Escape($FeatureRoot)
    $handRe = '(?im)^\s*add_subdirectory\s*\(\s*["'']?(?:\$\{CMAKE_SOURCE_DIR\}/)?' + $fr + '[/\\]'
    if ([regex]::IsMatch($Live, $handRe)) {
        return $false
    }
    $needle = [regex]::Escape("$FeatureRoot/*/CMakeLists.txt")
    $globVar = $null
    foreach ($glob in [regex]::Matches($Live, "(?im)^\s*file\s*\(\s*GLOB\b([^)]*)\)")) {
        $inside = $glob.Groups[1].Value
        if ($inside -notmatch $needle) { continue }
        foreach ($tok in [regex]::Matches($inside, "[A-Za-z_][A-Za-z0-9_]*")) {
            $name = $tok.Value
            if (@("GLOB", "CONFIGURE_DEPENDS", "LIST_DIRECTORIES", "RELATIVE", "TRUE", "FALSE") -contains $name.ToUpperInvariant()) {
                continue
            }
            $globVar = $name
            break
        }
        if ($globVar) { break }
    }
    if (-not $globVar) { return $false }
    $varEsc = [regex]::Escape($globVar)
    $foreach = [regex]::Match($Live, "(?is)foreach\s*\(\s*[A-Za-z_][A-Za-z0-9_]*\s+IN\s+LISTS\s+$varEsc\s*\)(.*?)endforeach\s*\(")
    if (-not $foreach.Success) { return $false }
    return [regex]::IsMatch($foreach.Groups[1].Value, "(?im)add_subdirectory\s*\(")
}

function Get-KeelMapStringList {
    param(
        $Value,
        [string]$Kind,
        [bool]$AllowEmpty,
        [switch]$Quiet
    )
    $legal = "docs/keel-leftover-map.json $Kind must be a JSON array of repo-relative strings"
    $badKind = $null
    if ($null -eq $Value) {
        if ($AllowEmpty) { return @() }
        $badKind = "$Kind is not a string list"
    } elseif ($Value -is [string]) {
        $badKind = "$Kind is not a string list"
    } elseif ($Value -is [bool] -or ($Value -is [ValueType] -and -not ($Value -is [System.Array]))) {
        $badKind = "$Kind is not a string list"
    } else {
        $arr = @($Value)
        if ($arr.Count -eq 0) {
            if ($AllowEmpty) { return @() }
            $badKind = "$Kind is empty"
        } else {
            $bad = @($arr | Where-Object { $_ -isnot [string] -or [string]::IsNullOrWhiteSpace($_) })
            if ($bad.Count -gt 0) {
                $badKind = "$Kind is not a string list"
            } else {
                return @($arr | ForEach-Object { [string]$_ })
            }
        }
    }
    if ($Quiet) { return $null }
    Fail $badKind $legal
}


function Normalize-KeelMapEntry([string]$Rel, [string]$Kind) {
    $raw = $Rel.Trim()
    $isDir = $raw.EndsWith("/") -or $raw.EndsWith("\")
    $norm = Normalize-RepoRel $raw $Kind "docs/keel-leftover-map.json $Kind (repo-relative prefix or exact file)"
    if ($isDir) { return "$norm/" }
    return $norm
}

function Test-KeelMapHit([string]$Entry, [string]$Rel) {
    $n = ($Rel -replace "\\", "/").Trim("/")
    if ($Entry.EndsWith("/")) {
        $prefix = $Entry.TrimEnd("/")
        return $n.Equals($prefix, [System.StringComparison]::OrdinalIgnoreCase) -or $n.StartsWith("$prefix/", [System.StringComparison]::OrdinalIgnoreCase)
    }
    return $n.Equals($Entry, [System.StringComparison]::OrdinalIgnoreCase)
}

function Test-JsonStringArray($Value) {
    # Quiet: a bad list stays false so the caller keeps its own Fail text.
    $listed = Get-KeelMapStringList $Value "value" $false -Quiet
    return $null -ne $listed
}


function Test-KeelJsonObject($Value) {
    if ($null -eq $Value) { return $false }
    if ($Value -is [string] -or $Value -is [bool] -or $Value -is [ValueType]) { return $false }
    if ($Value -is [System.Array] -or $Value -is [System.Collections.IList]) { return $false }
    return $true
}

function Test-StringList($Items) {
    $listed = Get-KeelMapStringList $Items "value" $false -Quiet
    return $null -ne $listed
}


function Test-KeelMatch([string]$Text, [string]$Pattern, [string]$Kind) {
    try {
        return [regex]::Match(
            $Text,
            $Pattern,
            [System.Text.RegularExpressions.RegexOptions]::None,
            [timespan]::FromSeconds(1)
        ).Success
    } catch [System.Text.RegularExpressions.RegexMatchTimeoutException] {
        Fail "$Kind timed out" "tools/keel-gate.json $Kind must match in under a second"
    }
}

function Test-KeelSkipDir([string]$Name) {
    $n = $Name.ToLowerInvariant()
    if (@("_work", "node_modules", "cmakefiles", ".git", "pb_data", "build", "build-tests", "build-dev") -contains $n) {
        return $true
    }
    return $n.StartsWith("build-android")
}

function Get-KeelHomeOf([string]$Rel) {
    $n = $Rel -replace "\\", "/"
    $prefix = "$featureRootName/"
    if ($n.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase) -or $n.Equals($featureRootName, [System.StringComparison]::OrdinalIgnoreCase)) {
        $parts = $n -split "/"
        if ($parts.Count -ge 2 -and $parts[1]) {
            return "feature:$($parts[1])"
        }
        return $null
    }
    foreach ($keelHome in $uniqueHomes) {
        if ($n.Equals($keelHome, [System.StringComparison]::OrdinalIgnoreCase) -or $n.StartsWith("$keelHome/", [System.StringComparison]::OrdinalIgnoreCase)) {
            return $keelHome
        }
    }
    return $null
}

function Test-KeelLeftoverSkipDir([string]$Name) {
    if (Test-KeelSkipDir $Name) { return $true }
    $n = $Name.ToLowerInvariant()
    return @("_local", "_verify", "_tmp", "coverage", ".nyc_output") -contains $n
}

function Test-KeelLeftoverHome([string]$Rel) {
    $n = ($Rel -replace "\\", "/").Trim("/")
    if ($n.Equals($featureRootName, [System.StringComparison]::OrdinalIgnoreCase)) {
        return $true
    }
    $owner = Get-KeelHomeOf $n
    if (-not $owner) { return $false }
    if ($owner.StartsWith("feature:")) {
        $fname = $owner.Substring("feature:".Length)
        foreach ($dir in $featureDirs) {
            if ($dir.Name.Equals($fname, [System.StringComparison]::OrdinalIgnoreCase)) {
                return $true
            }
        }
        return $false
    }
    return $true
}

function Test-KeelAllowHit([string]$Rel) {
    $n = ($Rel -replace "\\", "/").Trim("/")
    foreach ($a in $leftoverAllow) {
        if (Test-KeelMapHit $a $n) { return $true }
        if (-not $a.EndsWith("/")) {
            if ($a.StartsWith("$n/", [System.StringComparison]::OrdinalIgnoreCase)) { return $true }
        }
    }
    return $false
}

function Test-KeelGitIgnored([string]$Rel) {
    $gitDir = Join-Path $RepoRoot ".git"
    $gitPresent = $false
    try { $gitPresent = Test-Path -LiteralPath $gitDir } catch { $gitPresent = $false }
    if (-not $gitPresent) { return $false }
    $prev = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & git -C $RepoRoot check-ignore -q -- $Rel 2>$null | Out-Null
    $code = $LASTEXITCODE
    $ErrorActionPreference = $prev
    return $code -eq 0
}

function Test-KeelDagAllowed([string]$From, [string]$To) {
    if ($From -eq $To) { return $true }
    if ($From -eq "app") { return $true }
    if ($From.StartsWith("feature:")) {
        return ($To -eq "client" -or $To -eq "host" -or $To -eq "kit")
    }
    if ($From -eq "client") { return ($To -eq "kit") }
    if ($From -eq "host") { return ($To -eq "client" -or $To -eq "kit") }
    return $false
}

function Get-KeelDagLegal([string]$From, [string]$To) {
    if ($From -eq "client") {
        return "Client may import kit only. Shared types belong in kit/. Host and Feature headers are not Client includes."
    }
    if ($From.StartsWith("feature:") -and $To.StartsWith("feature:")) {
        return "Features must not import each other. App composes Features."
    }
    if ($From.StartsWith("feature:")) {
        return "A Feature may import Client, Host, and kit. It must not import app or another Feature."
    }
    if ($From -eq "host") {
        return "Host may import Client and kit. It must not import a Feature or app."
    }
    if ($From -eq "kit") {
        return "kit has no product imports."
    }
    return "Allowed imports: app -> Feature, Client, Host, kit; Feature -> Client, Host, kit; Client -> kit; Host -> Client, kit"
}

function Collapse-KeelRel([string]$Rel) {
    $kept = [System.Collections.Generic.List[string]]::new()
    foreach ($part in @(($Rel -replace "\\", "/").Trim("/") -split "/")) {
        if ($part -eq "" -or $part -eq ".") { continue }
        if ($part -eq "..") {
            if ($kept.Count -eq 0) { return $null }
            $kept.RemoveAt($kept.Count - 1)
            continue
        }
        $kept.Add($part)
    }
    if ($kept.Count -eq 0) { return $null }
    return ($kept -join "/")
}

function Strip-CppComments([string]$Text) {
    $noBlock = [regex]::Replace($Text, "(?s)/\*.*?\*/", " ")
    return (($noBlock -split "`r?`n") | ForEach-Object {
        $line = $_
        $cut = $line.IndexOf("//")
        if ($cut -ge 0) { $line = $line.Substring(0, $cut) }
        $line
    }) -join "`n"
}

function Get-KeelHomeFiles([string]$Abs) {
    $out = [System.Collections.Generic.List[System.IO.FileInfo]]::new()
    $stack = [System.Collections.Generic.Stack[string]]::new()
    $stack.Push($Abs)
    $codeExt = @(".cpp", ".cc", ".cxx", ".c++", ".h", ".hpp", ".qml", ".cmake")
    while ($stack.Count -gt 0) {
        $cur = $stack.Pop()
        try {
            $entries = @(Get-ChildItem -LiteralPath $cur -Force)
        } catch {
            Fail (RepoRel $cur) "home sources must be readable so the import DAG can run"
        }
        foreach ($entry in $entries) {
            if ($entry.PSIsContainer) {
                if ($entry.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { continue }
                if (Test-KeelSkipDir $entry.Name) { continue }
                $stack.Push($entry.FullName)
                continue
            }
            $ext = $entry.Extension.ToLowerInvariant()
            if (($codeExt -contains $ext) -or ($entry.Name -eq "CMakeLists.txt")) {
                $out.Add($entry)
            }
        }
    }
    return $out
}

function Emit-KeelDagEdge([string]$FromRel, [string]$FromHome, [string]$ToRel, [string]$Kind) {
    $toHome = Get-KeelHomeOf $ToRel
    if (-not $toHome) { return }
    if (Test-KeelDagAllowed $FromHome $toHome) { return }
    Fail "$FromRel $Kind $ToRel ($FromHome -> $toHome)" (Get-KeelDagLegal $FromHome $toHome)
}

function Get-KeelSubHome([string]$Rel) {
    $norm = ($Rel -replace "\\", "/")
    if ($norm -match "^client/([^/]+)/") { return $Matches[1] }
    return $null
}

function Test-KeelSubHomeInclude([string]$FromRel, [string]$ToRel) {
    if (-not $script:KeelSubHomes) { return }
    $fromNorm = ($FromRel -replace "\\", "/")
    $toNorm = ($ToRel -replace "\\", "/")
    if ($fromNorm -match "^client/(tests|qml)/") { return }
    if ($script:KeelAllowFiles -contains $fromNorm) { return }
    $fromSub = Get-KeelSubHome $fromNorm
    $toSub = Get-KeelSubHome $toNorm
    if (-not $fromSub -or -not $toSub -or $fromSub -eq $toSub) { return }
    if ($script:KeelSubHomes.PSObject.Properties.Name -notcontains $fromSub) {
        Fail "$fromNorm includes $toNorm" "$fromSub is not a listed client sub-home"
        return
    }
    $raw = $script:KeelSubHomes.$fromSub
    $allowed = @()
    if ($null -ne $raw) { $allowed = @($raw) }
    if ($allowed -notcontains $toSub) {
        Fail "$fromNorm includes $toNorm" "$fromSub may not include $toSub"
    }
}

function Test-KeelCppOutsideJsRoot([string]$Rel) {
    if (-not $script:KeelHostJsRoots) { return }
    $norm = ($Rel -replace "\\", "/")
    foreach ($root in @($script:KeelHostJsRoots)) {
        $prefix = (($root -replace "\\", "/").TrimEnd("/")) + "/"
        if ($norm.StartsWith($prefix) -and $norm -match "\.(cpp|h|hpp)$") {
            Fail "$norm is C++ under $root" "pb_hooks and pb_migrations stay JavaScript"
        }
    }
}

function Test-KeelJsHookRequire([string]$Rel, [string]$Body) {
    if (-not $script:KeelHostJsRoots) { return }
    $norm = ($Rel -replace "\\", "/")
    $under = $false
    foreach ($root in @($script:KeelHostJsRoots)) {
        $prefix = (($root -replace "\\", "/").TrimEnd("/")) + "/"
        if ($norm.StartsWith($prefix)) { $under = $true }
    }
    if (-not $under) { return }
    if ($Body -match "require\s*\(\s*['\`"][^'\`"]+\.(cpp|h|hpp)['\`"]") {
        Fail "$norm requires a C++ path" "a JS hook root does not load C++"
    }
}

function Test-KeelIncludeUnderJsRoot([string]$FromRel, [string]$ToRel) {
    if (-not $script:KeelHostJsRoots) { return }
    $toNorm = ($ToRel -replace "\\", "/")
    foreach ($root in @($script:KeelHostJsRoots)) {
        $prefix = (($root -replace "\\", "/").TrimEnd("/")) + "/"
        if ($toNorm.StartsWith($prefix)) {
            Fail "$FromRel includes $toNorm" "host C++ does not include a JS hook root"
        }
    }
}

function Initialize-KeelRepoRoot {
    if (-not $RepoRoot) {
        $RepoRoot = Join-Path $PSScriptRoot ".."
    }
    try {
        $resolved = (Resolve-Path -LiteralPath $RepoRoot).Path
        # Get-Item FullName expands an 8.3 TEMP (C:\Users\RUNNER~1\...) to the
        # long path Get-ChildItem later returns. A Resolve-Path prefix match
        # treats those as outside the repo, which is what the Server gate's
        # keel-check tests hit on windows-2022.
        $RepoRoot = (Get-Item -LiteralPath $resolved -Force).FullName
    } catch {
        Fail "RepoRoot does not exist" "Run tools/keel-check.ps1 from the product repo, or pass -RepoRoot"
    }
}

function Read-KeelGate {
    $gatePath = Join-Path $RepoRoot "tools\keel-gate.json"
    try {
        $gateExists = Test-Path -LiteralPath $gatePath -PathType Leaf
    } catch {
        Fail "tools/keel-gate.json could not be read" "tools/keel-gate.json required keys: product_lock, has_host, feature_root, unique_homes, gate_file, gate_must_contain, verify_headings"
    }
    if (-not $gateExists) {
        Fail "tools/keel-gate.json is missing" "tools/keel-gate.json required keys: product_lock, has_host, feature_root, unique_homes, gate_file, gate_must_contain, verify_headings"
    }
    try {
        $gateJson = Get-Content -LiteralPath $gatePath -Raw
    } catch {
        Fail "tools/keel-gate.json could not be read" "tools/keel-gate.json required keys listed in docs/keel.md"
    }
    if ([string]::IsNullOrWhiteSpace($gateJson)) {
        Fail "tools/keel-gate.json is empty" "tools/keel-gate.json required keys listed in docs/keel.md"
    }
    $gate = $null
    try {
        $gate = $gateJson | ConvertFrom-Json
    } catch {
        Fail "tools/keel-gate.json is not valid JSON" "tools/keel-gate.json required keys listed in docs/keel.md"
    }
    if ($gateJson.TrimStart().StartsWith("[")) {
        Fail "tools/keel-gate.json is not an object" "tools/keel-gate.json required keys listed in docs/keel.md"
    }
    if (-not (Test-KeelJsonObject $gate)) {
        Fail "tools/keel-gate.json is not an object" "tools/keel-gate.json required keys listed in docs/keel.md"
    }
    $gateNames = @($gate.PSObject.Properties | ForEach-Object { $_.Name })
    foreach ($req in @("product_lock", "has_host", "feature_root", "unique_homes", "gate_file", "gate_must_contain", "verify_headings")) {
        if ($gateNames -notcontains $req) {
            Fail "tools/keel-gate.json missing $req" "tools/keel-gate.json required keys listed in docs/keel.md"
        }
    }
    if ($gate.product_lock -isnot [bool]) {
        Fail "product_lock is not a JSON boolean" "tools/keel-gate.json product_lock must be false or true"
    }
    if ($gate.has_host -isnot [bool]) {
        Fail "has_host is not a JSON boolean" "tools/keel-gate.json has_host must be false or true"
    }

    $productLock = [bool]$gate.product_lock
    $hasHost = [bool]$gate.has_host
    if ($gate.feature_root -isnot [string] -or [string]::IsNullOrWhiteSpace($gate.feature_root)) {
        Fail "feature_root is not a string" "tools/keel-gate.json feature_root (usually features)"
    }
    if ($gate.gate_file -isnot [string] -or [string]::IsNullOrWhiteSpace($gate.gate_file)) {
        Fail "gate_file is not a string" "tools/keel-gate.json gate_file (the one CI definition)"
    }
    $featureRootName = Normalize-RepoRel ([string]$gate.feature_root) "feature_root" "tools/keel-gate.json feature_root (usually features)"
    $gateRel = Normalize-RepoRel ([string]$gate.gate_file) "gate_file" "tools/keel-gate.json gate_file (the one CI definition)"
    if (-not (Test-JsonStringArray $gate.unique_homes)) {
        Fail "unique_homes is not a string list" "unique_homes must be the JSON array client, kit, app, and host only when has_host is true"
    }
    if (-not (Test-JsonStringArray $gate.gate_must_contain)) {
        Fail "gate_must_contain is empty or not a string list" "tools/keel-gate.json gate_must_contain listing keel-check and the product's configure, build, and test commands"
    }
    if (-not (Test-JsonStringArray $gate.verify_headings)) {
        Fail "verify_headings is empty or not a string list" "tools/keel-gate.json verify_headings from the product annex"
    }
    $uniqueHomes = @($gate.unique_homes)
    $needles = @($gate.gate_must_contain)
    $requiredH2 = @($gate.verify_headings)
    if (@($uniqueHomes | ForEach-Object { $_.ToLowerInvariant() } | Select-Object -Unique).Count -ne $uniqueHomes.Count) {
        Fail "unique_homes has duplicates" "unique_homes must list each home once"
    }
    $secretPattern = ""
    $storagePattern = ""
    if ($gateNames -contains "secret_pattern") {
        if ($gate.secret_pattern -isnot [string]) {
            Fail "secret_pattern is not a string" "tools/keel-gate.json secret_pattern must be a regex string, or omit the key"
        }
        $secretPattern = $gate.secret_pattern
    }
    if ($gateNames -contains "storage_pattern") {
        if ($gate.storage_pattern -isnot [string]) {
            Fail "storage_pattern is not a string" "tools/keel-gate.json storage_pattern must be a regex string, or omit the key"
        }
        $storagePattern = $gate.storage_pattern
    }
    if ($secretPattern) {
        try { [void][regex]::new($secretPattern) } catch {
            Fail "secret_pattern is not a valid regex" "tools/keel-gate.json secret_pattern as a .NET regex, or omit the key"
        }
    }
    if ($storagePattern) {
        try { [void][regex]::new($storagePattern) } catch {
            Fail "storage_pattern is not a valid regex" "tools/keel-gate.json storage_pattern as a .NET regex, or omit the key"
        }
    }
    $leftoverEnabled = $false
    $leftoverGone = @()
    $leftoverAllow = @()
    $leftoverMapRel = ""
    if ($gateNames -contains "leftover_map") {
        if ($null -eq $gate.leftover_map -or $gate.leftover_map -isnot [string] -or [string]::IsNullOrWhiteSpace([string]$gate.leftover_map)) {
            Fail "leftover_map is not a string" "tools/keel-gate.json leftover_map must be a relative path, or omit the key"
        }
        $leftoverMapRel = Normalize-RepoRel ([string]$gate.leftover_map) "leftover_map" "tools/keel-gate.json leftover_map (same path rules as gate_file)"
        $mapPath = Join-Path $RepoRoot ($leftoverMapRel -replace "/", "\")
        $mapText = RequireNonEmptyLeaf $mapPath $leftoverMapRel "$leftoverMapRel JSON object with gone and allow"
        $map = $null
        try {
            $map = $mapText | ConvertFrom-Json
        } catch {
            Fail "$leftoverMapRel is not valid JSON" "$leftoverMapRel JSON object with gone and allow"
        }
        if ($mapText.TrimStart().StartsWith("[")) {
            Fail "$leftoverMapRel is not an object" "$leftoverMapRel JSON object with gone and allow"
        }
        if (-not (Test-KeelJsonObject $map)) {
            Fail "$leftoverMapRel is not an object" "$leftoverMapRel JSON object with gone and allow"
        }
        $mapNames = @($map.PSObject.Properties | ForEach-Object { $_.Name })
        if ($mapNames -notcontains "gone") {
            Fail "$leftoverMapRel missing gone" "$leftoverMapRel JSON object with gone and allow"
        }
        if ($mapNames -notcontains "allow") {
            Fail "$leftoverMapRel missing allow" "$leftoverMapRel JSON object with gone and allow"
        }
        $goneRaw = Get-KeelMapStringList $map.gone "gone" $true
        $allowRaw = Get-KeelMapStringList $map.allow "allow" $false
        $leftoverGone = @($goneRaw | ForEach-Object { Normalize-KeelMapEntry $_ "gone" })
        $leftoverAllow = @($allowRaw | ForEach-Object { Normalize-KeelMapEntry $_ "allow" })
        foreach ($g in $leftoverGone) {
            $gRel = $g.TrimEnd("/")
            foreach ($a in $leftoverAllow) {
                $aRel = $a.TrimEnd("/")
                if ((Test-KeelMapHit $g $aRel) -or (Test-KeelMapHit $a $gRel)) {
                    Fail "$leftoverMapRel gone overlaps allow" "$leftoverMapRel gone and allow must be disjoint"
                }
            }
        }
        $leftoverEnabled = $true
    }
}

function Test-KeelUniqueHomes {
    $expectedHomes = @("client", "kit", "app")
    if ($hasHost) { $expectedHomes += "host" }
    if ($uniqueHomes.Count -ne $expectedHomes.Count) {
        Fail "unique_homes does not match has_host" "unique_homes must be client, kit, app, and host only when has_host is true"
    }
    foreach ($keelHome in $uniqueHomes) {
        if ($expectedHomes -notcontains $keelHome) {
            Fail "unique_homes does not match has_host" "unique_homes must be client, kit, app, and host only when has_host is true"
        }
    }
}

function Test-KeelWorkflow {
    $specPath = Join-Path $RepoRoot "docs\keel.md"
    [void](RequireNonEmptyLeaf $specPath "docs/keel.md" "docs/keel.md (Keel kernel)")

    $workflowPath = Join-Path $RepoRoot ($gateRel -replace "/", "\")
    $workflow = RequireNonEmptyLeaf $workflowPath $gateRel "$gateRel (the one product CI gate named in keel-gate.json)"
    $workflowLive = Strip-HashComments $workflow
    if ([string]::IsNullOrWhiteSpace($workflowLive)) {
        Fail "$gateRel has no non-comment lines" "$gateRel must run tools/keel-check.ps1 then the product's configure, build, and tests"
    }
    foreach ($needle in $needles) {
        if (-not $workflowLive.Contains($needle)) {
            Fail "$gateRel does not contain $needle" "$gateRel must run tools/keel-check.ps1 then the product's configure, build, and tests"
        }
    }
}

function Test-KeelFeatures {
    $featureRoot = Join-Path $RepoRoot $featureRootName
    $featureCount = 0
    $featureRootState = "absent"
    $featureRootPresent = $false
    $featureDirs = @()
    try {
        $featureRootPresent = Test-Path -LiteralPath $featureRoot
    } catch {
        Fail "$featureRootName could not be listed" "$featureRootName/<name>/ as a Feature folder with CMakeLists.txt and verify.md"
    }
    if ($featureRootPresent) {
        try {
            $featureRootItem = Get-Item -LiteralPath $featureRoot -Force
        } catch {
            Fail "$featureRootName could not be listed" "$featureRootName/<name>/ as a Feature folder with CMakeLists.txt and verify.md"
        }
        if (-not $featureRootItem.PSIsContainer) {
            Fail "$featureRootName exists and is not a directory" "$featureRootName/<name>/ as a Feature folder with CMakeLists.txt and verify.md"
        }
        if ($featureRootItem.Attributes -band [System.IO.FileAttributes]::ReparsePoint) {
            Fail "$featureRootName is a reparse point" "$featureRootName must be a real directory under the repo"
        }
        $featureRootState = "present"
        try {
            $featureDirs = @(Get-ChildItem -LiteralPath $featureRoot -Directory -Force)
        } catch {
            Fail "$featureRootName could not be listed" "$featureRootName/<name>/ as a Feature folder with CMakeLists.txt and verify.md"
        }
        $featureCount = $featureDirs.Count
        $scanExt = @(".cpp", ".cc", ".cxx", ".c++", ".h", ".hpp", ".ps1", ".cmake")
        foreach ($dir in $featureDirs) {
            $rel = "$featureRootName/$($dir.Name)"
            if ($dir.Attributes -band [System.IO.FileAttributes]::ReparsePoint) {
                Fail "$rel is a reparse point" "$rel must be a real Feature folder under the repo"
            }
            $cmake = Join-Path $dir.FullName "CMakeLists.txt"
            $verify = Join-Path $dir.FullName "verify.md"
            [void](RequireNonEmptyLeaf $cmake "$rel/CMakeLists.txt" "$rel/CMakeLists.txt (globbed, not listed in the CI gate file)")
            $verifyText = RequireNonEmptyLeaf $verify "$rel/verify.md" "$rel/verify.md with the product verify_headings"
            $found = [regex]::Matches($verifyText, "(?m)^ {0,3}##[ \t]+(.+?)(?:[ \t]+#+)?[ \t]*\r?$") | ForEach-Object { $_.Groups[1].Value.Trim() }
            $idx = 0
            foreach ($heading in $found) {
                if ($idx -ge $requiredH2.Count) { break }
                if ($heading -ceq $requiredH2[$idx]) { $idx++ }
            }
            if ($idx -ne $requiredH2.Count) {
                Fail "$rel/verify.md is missing verify_headings in order" ("$rel/verify.md must contain ## " + ($requiredH2 -join ", ## ") + " in that order")
            }
            try {
                $scanFiles = @(Get-ChildItem -LiteralPath $dir.FullName -Recurse -File -Force | Where-Object {
                    ($scanExt -contains $_.Extension.ToLower()) -or ($_.Name -eq "CMakeLists.txt")
                })
            } catch {
                Fail "$rel could not be listed" "$rel/ sources must be readable so secret_pattern and storage_pattern can run"
            }
            foreach ($file in $scanFiles) {
                $fileRel = RepoRel $file.FullName
                try {
                    $text = Get-Content -LiteralPath $file.FullName -Raw
                } catch {
                    Fail "$fileRel could not be read" "Feature sources must be readable so secret_pattern and storage_pattern can run"
                }
                if (-not $text) { continue }
                if ($secretPattern -and (Test-KeelMatch $text $secretPattern "secret_pattern")) {
                    Fail "$fileRel matches secret_pattern" "Host contract from host/. Host configure may read named secrets. Feature code may not."
                }
                if ($storagePattern -and (Test-KeelMatch $text $storagePattern "storage_pattern")) {
                    Fail "$fileRel matches storage_pattern" "Originate a Client command. Client executes the write. Feature folders do not open the database."
                }
            }
        }
    }
}

function Test-KeelRootCmake {
    $rootLive = $null
    $globLegal = "CMakeLists.txt file(GLOB ... $featureRootName/*/CMakeLists.txt) and add_subdirectory each. Do not list Feature folders by hand."
    if ($featureRootPresent -or $productLock) {
        $rootCmake = Join-Path $RepoRoot "CMakeLists.txt"
        $rootCmakeLegal = if ($featureRootPresent) { $globLegal } else { "CMakeLists.txt that add_subdirectory the unique homes" }
        $rootText = RequireNonEmptyLeaf $rootCmake "CMakeLists.txt" $rootCmakeLegal
        $rootLive = Strip-HashComments $rootText
    }
    if ($featureRootPresent) {
        if (-not $rootLive -or -not (Test-KeelFeatureGlobJoin $rootLive $featureRootName)) {
            Fail "root CMakeLists.txt does not glob Feature CMakeLists" $globLegal
        }
    }
}

function Test-KeelProductLock {
    if ($productLock) {
        foreach ($keelHome in $uniqueHomes) {
            $homeCmake = Join-Path $RepoRoot "$keelHome\CMakeLists.txt"
            [void](RequireNonEmptyLeaf $homeCmake "$keelHome/CMakeLists.txt" "$keelHome/CMakeLists.txt included from root with add_subdirectory($keelHome)")
            $homeEsc = [regex]::Escape($keelHome)
            if ($rootLive -notmatch "(?m)^\s*add_subdirectory\s*\(\s*`"?$homeEsc`"?[\s,)]") {
                Fail "root CMakeLists.txt does not add_subdirectory($keelHome)" "CMakeLists.txt add_subdirectory($keelHome) as its own live line. Do not list $keelHome sources in the root file."
            }
        }
        $verifyHomes = @($uniqueHomes | Where-Object { $_ -eq "client" -or $_ -eq "host" })
        foreach ($keelHome in $verifyHomes) {
            $verifyHomeRel = "$keelHome/verify.md"
            $verifyHome = Join-Path $RepoRoot "$keelHome\verify.md"
            [void](RequireNonEmptyLeaf $verifyHome $verifyHomeRel "$verifyHomeRel present and non-empty")
        }
    }
}

function Test-KeelLeftovers {
    if ($leftoverEnabled) {
        $stack = [System.Collections.Generic.Stack[string]]::new()
        $stack.Push($RepoRoot)
        while ($stack.Count -gt 0) {
            $cur = $stack.Pop()
            try {
                $entries = @(Get-ChildItem -LiteralPath $cur -Force)
            } catch {
                Fail (RepoRel $cur) "$leftoverMapRel leftover mapping must be able to list the repo"
            }
            foreach ($entry in $entries) {
                if ($entry.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { continue }
                # git's own store is never product structure, and whether it is a
                # directory or a file is a git implementation detail: in a linked
                # worktree .git is a FILE holding "gitdir: ...". Skipping it only
                # in the PSIsContainer branch below therefore failed every linked
                # worktree with ".git is not mapped" - no unique home, not in
                # allow, and never gitignored, because git does not ignore itself.
                if ($entry.Name -eq ".git") { continue }
                $rel = RepoRel $entry.FullName
                $display = $rel
                if ($entry.PSIsContainer) { $display = "$rel/" }
                $isGone = $false
                foreach ($g in $leftoverGone) {
                    if (Test-KeelMapHit $g $rel) { $isGone = $true; break }
                }
                if ($isGone) {
                    Fail "$display is a leftover path" "client/, host/, kit/, app/, or features/<name>/"
                }
                if ($entry.PSIsContainer) {
                    if (Test-KeelLeftoverSkipDir $entry.Name) { continue }
                    $stack.Push($entry.FullName)
                }
                if (Test-KeelLeftoverHome $rel) { continue }
                if (Test-KeelAllowHit $rel) { continue }
                if (Test-KeelGitIgnored $rel) { continue }
                Fail "$display is not mapped" "$leftoverMapRel allow, or a unique home / Feature folder"
            }
        }
    }
}

function Test-KeelImportDag {
    $scanRoots = [System.Collections.Generic.List[object]]::new()
    if ($featureRootPresent -and $featureCount -gt 0) {
        foreach ($dir in $featureDirs) {
            $scanRoots.Add([pscustomobject]@{ Home = "feature:$($dir.Name)"; Path = $dir.FullName })
        }
    }
    foreach ($keelHome in $uniqueHomes) {
        $homePath = Join-Path $RepoRoot $keelHome
        $homeExists = $false
        try { $homeExists = Test-Path -LiteralPath $homePath -PathType Container } catch { $homeExists = $false }
        if ($homeExists) {
            $scanRoots.Add([pscustomobject]@{ Home = $keelHome; Path = $homePath })
        }
    }

    $headerByName = @{}
    $targetHome = @{}
    $uriHome = @{}
    $homeFiles = [System.Collections.Generic.List[object]]::new()
    foreach ($root in $scanRoots) {
        foreach ($file in @(Get-KeelHomeFiles $root.Path)) {
            $rel = RepoRel $file.FullName
            $homeFiles.Add([pscustomobject]@{ Home = $root.Home; Rel = $rel; Path = $file.FullName; Name = $file.Name })
            $ext = $file.Extension.ToLowerInvariant()
            if ($ext -eq ".h" -or $ext -eq ".hpp") {
                $key = $file.Name.ToLowerInvariant()
                if (-not $headerByName.ContainsKey($key)) {
                    $headerByName[$key] = [System.Collections.Generic.List[string]]::new()
                }
                $headerByName[$key].Add($rel)
            }
        }
    }

    foreach ($file in $homeFiles) {
        if ($file.Name -ne "CMakeLists.txt" -and [IO.Path]::GetExtension($file.Name).ToLowerInvariant() -ne ".cmake") {
            continue
        }
        try {
            $cmakeText = Get-Content -LiteralPath $file.Path -Raw
        } catch {
            Fail "$($file.Rel) could not be read" "CMake files must be readable so the import DAG can run"
        }
        if (-not $cmakeText) { continue }
        $cmakeLive = Strip-HashComments $cmakeText
        foreach ($m in [regex]::Matches($cmakeLive, "(?im)(?:qt_add_library|add_library|qt_add_executable|add_executable)\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)")) {
            $targetHome[$m.Groups[1].Value] = $file.Home
        }
        foreach ($m in [regex]::Matches($cmakeLive, "(?is)qt_add_qml_module\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)\s+([^)]*)\)")) {
            $inner = $m.Groups[2].Value
            $uriMatch = [regex]::Match($inner, "(?im)\bURI\s+([A-Za-z_][A-Za-z0-9_.]*)")
            if ($uriMatch.Success) {
                $uriHome[$uriMatch.Groups[1].Value] = $file.Home
            }
        }
    }

    $script:KeelSubHomes = $null
    $script:KeelAllowFiles = @()
    $script:KeelHostJsRoots = @()
    if ($gate.PSObject.Properties.Name -contains "sub_homes" -and $gate.sub_homes) {
        $subHomes = $gate.sub_homes
        if ($subHomes.PSObject.Properties.Name -contains "client" -and $subHomes.client) {
            $script:KeelSubHomes = $subHomes.client
        }
        if ($subHomes.PSObject.Properties.Name -contains "allow_files" -and $subHomes.allow_files) {
            # Windows PowerShell unwraps a one-element JSON array into a string.
            $script:KeelAllowFiles = @(@($subHomes.allow_files) | ForEach-Object { ($_ -replace "\\", "/") })
        }
        if ($subHomes.PSObject.Properties.Name -contains "host_js_roots" -and $subHomes.host_js_roots) {
            $script:KeelHostJsRoots = @(@($subHomes.host_js_roots))
        }
    }

    foreach ($file in ($homeFiles | Sort-Object Rel)) {
        try {
            $text = Get-Content -LiteralPath $file.Path -Raw
        } catch {
            Fail "$($file.Rel) could not be read" "home sources must be readable so the import DAG can run"
        }
        if (-not $text) { continue }
        $ext = [IO.Path]::GetExtension($file.Name).ToLowerInvariant()
        $isCmake = ($file.Name -eq "CMakeLists.txt" -or $ext -eq ".cmake")
        $isQml = ($ext -eq ".qml")
        $isCpp = (@(".cpp", ".cc", ".cxx", ".c++", ".h", ".hpp") -contains $ext)

        if ($isCpp) {
            Test-KeelCppOutsideJsRoot $file.Rel
            $live = Strip-CppComments $text
            foreach ($m in [regex]::Matches($live, '(?m)^\s*#include\s+"([^"]+)"')) {
                $inc = $m.Groups[1].Value.Trim()
                if (-not $inc) { continue }
                $incNorm = ($inc -replace "\\", "/")
                $fromDir = ""
                $slash = $file.Rel.LastIndexOf("/")
                if ($slash -ge 0) { $fromDir = $file.Rel.Substring(0, $slash) }
                $relTry = if ($fromDir) { Collapse-KeelRel "$fromDir/$incNorm" } else { Collapse-KeelRel $incNorm }
                $resolved = $null
                if ($relTry) {
                    $absTry = Join-Path $RepoRoot ($relTry -replace "/", "\")
                    try {
                        if (Test-Path -LiteralPath $absTry -PathType Leaf) {
                            $resolved = RepoRel ((Get-Item -LiteralPath $absTry).FullName)
                        }
                    } catch { }
                }
                if (-not $resolved) {
                    $base = [IO.Path]::GetFileName($incNorm)
                    $key = $base.ToLowerInvariant()
                    if ($headerByName.ContainsKey($key)) {
                        $hits = @($headerByName[$key])
                        if ($hits.Count -eq 1) {
                            $resolved = $hits[0]
                        } elseif ($hits.Count -gt 1) {
                            Fail "$($file.Rel) include $inc is ambiguous ($($hits -join ', '))" "Each header basename must live in one home, or the include path must be relative"
                        }
                    }
                }
                if ($resolved) {
                    Emit-KeelDagEdge $file.Rel $file.Home $resolved "imports"
                    Test-KeelSubHomeInclude $file.Rel $resolved
                    Test-KeelIncludeUnderJsRoot $file.Rel $resolved
                }
            }
        }

        $isJs = (@(".js", ".mjs") -contains $ext)
        if ($isJs) {
            Test-KeelJsHookRequire $file.Rel $text
        }

        if ($isQml) {
            $live = Strip-CppComments $text
            foreach ($m in [regex]::Matches($live, '(?m)^\s*import\s+([A-Za-z_][A-Za-z0-9_.]*)')) {
                $uri = $m.Groups[1].Value
                if ($uriHome.ContainsKey($uri)) {
                    $toHome = $uriHome[$uri]
                    if (-not (Test-KeelDagAllowed $file.Home $toHome)) {
                        Fail "$($file.Rel) imports $uri ($($file.Home) -> $toHome)" (Get-KeelDagLegal $file.Home $toHome)
                    }
                }
            }
        }

        if ($isCmake) {
            $cmakeLive = Strip-HashComments $text
            foreach ($m in [regex]::Matches($cmakeLive, "(?is)target_link_libraries\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)\s+([^)]*)\)")) {
                $fromTarget = $m.Groups[1].Value
                if (-not $targetHome.ContainsKey($fromTarget)) { continue }
                $fromHome = $targetHome[$fromTarget]
                foreach ($tok in [regex]::Matches($m.Groups[2].Value, "[A-Za-z_][A-Za-z0-9_]*")) {
                    $name = $tok.Value
                    if (@("PUBLIC", "PRIVATE", "INTERFACE", "NOT", "AND", "OR") -contains $name) { continue }
                    if (-not $targetHome.ContainsKey($name)) { continue }
                    $toHome = $targetHome[$name]
                    if (-not (Test-KeelDagAllowed $fromHome $toHome)) {
                        Fail "$($file.Rel) links $name ($fromHome -> $toHome)" (Get-KeelDagLegal $fromHome $toHome)
                    }
                }
            }
            foreach ($m in [regex]::Matches($cmakeLive, "(?is)qt_add_qml_module\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)\s+([^)]*)\)")) {
                $fromTarget = $m.Groups[1].Value
                $fromHome = $file.Home
                if ($targetHome.ContainsKey($fromTarget)) { $fromHome = $targetHome[$fromTarget] }
                $depMatch = [regex]::Match($m.Groups[2].Value, "(?is)\bDEPENDENCIES\s+(.+)$")
                if (-not $depMatch.Success) { continue }
                foreach ($tok in [regex]::Matches($depMatch.Groups[1].Value, "[A-Za-z_][A-Za-z0-9_.]*")) {
                    $name = $tok.Value
                    if (@("QML_FILES", "SOURCES", "RESOURCES", "NO_PLUGIN", "NO_RESOURCE_TARGET", "OUTPUT_DIRECTORY", "VERSION", "URI", "CLASS_NAME", "PLUGIN_TARGET", "DEPENDENCIES") -contains $name) { continue }
                    if ($uriHome.ContainsKey($name)) {
                        $toHome = $uriHome[$name]
                        if (-not (Test-KeelDagAllowed $fromHome $toHome)) {
                            Fail "$($file.Rel) QML DEPENDENCIES $name ($fromHome -> $toHome)" (Get-KeelDagLegal $fromHome $toHome)
                        }
                    }
                }
            }
        }
    }
}

# Dot-sourced so each check reads the variables the one before it set.
. Initialize-KeelRepoRoot
. Read-KeelGate
. Test-KeelUniqueHomes
. Test-KeelWorkflow
. Test-KeelFeatures
. Test-KeelRootCmake
. Test-KeelProductLock
. Test-KeelLeftovers
. Test-KeelImportDag

Write-Host "keel-check: ok (product_lock=$productLock has_host=$hasHost features=$featureCount feature_root=$featureRootName/$featureRootState)"
exit 0
