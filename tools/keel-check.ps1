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

function Test-JsonStringArray($Value) {
    if ($null -eq $Value) { return $false }
    if ($Value -is [string]) { return $false }
    return (Test-StringList $Value)
}

function Test-KeelJsonObject($Value) {
    if ($null -eq $Value) { return $false }
    if ($Value -is [string] -or $Value -is [bool] -or $Value -is [ValueType]) { return $false }
    if ($Value -is [System.Array] -or $Value -is [System.Collections.IList]) { return $false }
    return $true
}

function Test-StringList($Items) {
    if ($null -eq $Items) { return $false }
    $arr = @($Items)
    if ($arr.Count -eq 0) { return $false }
    $bad = @($arr | Where-Object { $_ -isnot [string] -or [string]::IsNullOrWhiteSpace($_) })
    return $bad.Count -eq 0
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

if (-not $RepoRoot) {
    $RepoRoot = Join-Path $PSScriptRoot ".."
}
try {
    $RepoRoot = (Resolve-Path -LiteralPath $RepoRoot).Path
} catch {
    Fail "RepoRoot does not exist" "Run tools/keel-check.ps1 from the product repo, or pass -RepoRoot"
}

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

$featureRoot = Join-Path $RepoRoot $featureRootName
$featureCount = 0
$featureRootState = "absent"
$featureRootPresent = $false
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

if ($productLock) {
    $rootCmake = Join-Path $RepoRoot "CMakeLists.txt"
    $rootText = RequireNonEmptyLeaf $rootCmake "CMakeLists.txt" "CMakeLists.txt that add_subdirectory the unique homes"
    $rootLive = Strip-HashComments $rootText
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

Write-Host "keel-check: ok (product_lock=$productLock has_host=$hasHost features=$featureCount feature_root=$featureRootName/$featureRootState)"
exit 0
