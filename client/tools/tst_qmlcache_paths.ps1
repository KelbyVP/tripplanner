# qmlcachegen names its .cpp output from the QML file's path relative to the
# directory that registers the module. A relative path that contains ".."
# becomes an output directory ninja will not mkdir. This is the failure
# TripPlannerRouteMap hit: client/CMakeLists.txt listed
# ${CMAKE_SOURCE_DIR}/features/travel/qml/FlightRouteMap.qml.
#
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI.
$ErrorActionPreference = "Stop"

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$script:Failures = @()

function Add-Fail([string]$msg) {
    $script:Failures += $msg
}

function Strip-CmakeComments([string]$text) {
    $out = New-Object System.Collections.Generic.List[string]
    foreach ($line in ($text -split "`r?`n")) {
        $cut = $line
        $inString = $false
        for ($i = 0; $i -lt $line.Length; $i++) {
            $ch = $line[$i]
            if ($ch -eq '"') { $inString = -not $inString }
            elseif (($ch -eq '#') -and (-not $inString)) {
                $cut = $line.Substring(0, $i)
                break
            }
        }
        $out.Add($cut)
    }
    return ($out -join "`n")
}

function Get-ParenBlock([string]$text, [int]$openIndex) {
    $depth = 0
    $inString = $false
    for ($i = $openIndex; $i -lt $text.Length; $i++) {
        $ch = $text[$i]
        if ($ch -eq '"') { $inString = -not $inString; continue }
        if ($inString) { continue }
        if ($ch -eq '(') { $depth++ }
        elseif ($ch -eq ')') {
            $depth--
            if ($depth -eq 0) {
                return $text.Substring($openIndex + 1, $i - $openIndex - 1)
            }
        }
    }
    return $null
}

function Get-FirstIdent([string]$block) {
    if ($block -match '(?s)^\s*([A-Za-z_][A-Za-z0-9_]*)') { return $Matches[1] }
    return ""
}

function Norm-Dir([string]$p) {
    $full = [System.IO.Path]::GetFullPath($p)
    return $full.TrimEnd('\').ToLowerInvariant()
}

function Get-QmlTokens([string]$block) {
    $found = @()
    foreach ($m in [regex]::Matches($block, '"([^"]+\.qml)"')) {
        $found += $m.Groups[1].Value
    }
    foreach ($m in [regex]::Matches($block, '(?m)(^|[\s])(\$\{CMAKE_SOURCE_DIR\}/[^\s\)]+\.qml)')) {
        $found += $m.Groups[2].Value
    }
    foreach ($m in [regex]::Matches($block, '(?m)(^|[\s])(\$\{CMAKE_CURRENT_SOURCE_DIR\}/[^\s\)]+\.qml)')) {
        $found += $m.Groups[2].Value
    }
    return @($found | Select-Object -Unique)
}

function Resolve-QmlPath([string]$token, [string]$scopeDir) {
    $t = $token.Replace('\', '/')
    if ($t.StartsWith('${CMAKE_SOURCE_DIR}/')) {
        $rel = $t.Substring('${CMAKE_SOURCE_DIR}/'.Length)
        return (Join-Path $RepoRoot ($rel -replace '/', '\')).Replace('\', '/')
    }
    if ($t.StartsWith('${CMAKE_CURRENT_SOURCE_DIR}/')) {
        $rel = $t.Substring('${CMAKE_CURRENT_SOURCE_DIR}/'.Length)
        return (Join-Path $scopeDir ($rel -replace '/', '\')).Replace('\', '/')
    }
    if ($t -match '^[A-Za-z]:/') {
        return $t
    }
    return (Join-Path $scopeDir ($t -replace '/', '\')).Replace('\', '/')
}

function Test-RelativeHasDotDot([string]$scopeDir, [string]$absPath) {
    $scope = $scopeDir.TrimEnd('\').Replace('\', '/')
    $abs = $absPath.Replace('\', '/')
    $scopeUri = New-Object System.Uri ($scope + '/')
    $fileUri = New-Object System.Uri ($abs)
    $rel = $scopeUri.MakeRelativeUri($fileUri).ToString()
    $rel = [System.Uri]::UnescapeDataString($rel).Replace('\', '/')
    $parts = $rel -split '/'
    return ($parts -contains '..')
}

function Get-Functions([string]$text) {
    $funcs = @{}
    $rx = [regex]'function\s*\(\s*([A-Za-z0-9_]+)\s*\)'
    foreach ($m in $rx.Matches($text)) {
        $name = $m.Groups[1].Value
        $open = $text.IndexOf('(', $m.Index)
        # The function( name ) parens are not the body. Body runs until endfunction.
        $end = $text.IndexOf('endfunction', $m.Index)
        if ($end -lt 0) { continue }
        $body = $text.Substring($m.Index, $end - $m.Index)
        $funcs[$name] = $body
    }
    return $funcs
}

function Get-FileScopeText([string]$text) {
    $rx = [regex]'(?s)function\s*\(\s*[A-Za-z0-9_]+\s*\).*?endfunction\(\s*\)'
    return $rx.Replace($text, '')
}

$scanRoots = @(
    (Join-Path $RepoRoot "client"),
    (Join-Path $RepoRoot "app"),
    (Join-Path $RepoRoot "features"),
    (Join-Path $RepoRoot "kit\cmake"),
    (Join-Path $RepoRoot "cmake")
)
$files = @()
$rootLists = Join-Path $RepoRoot "CMakeLists.txt"
$files += Get-Item $rootLists
foreach ($root in $scanRoots) {
    if (-not (Test-Path $root)) { continue }
    $files += Get-ChildItem $root -Recurse -Include CMakeLists.txt,*.cmake -File |
        Where-Object { $_.FullName -notmatch '\\_work\\|\\vendor\\|\\build\\' }
}

$registrations = @()
$creations = @()
foreach ($file in $files) {
    $raw = Get-Content $file.FullName -Raw
    if (-not $raw) { continue }
    $text = Strip-CmakeComments $raw
    $funcs = Get-Functions $text
    foreach ($name in $funcs.Keys) {
        $body = $funcs[$name]
        foreach ($cmd in @('qt_add_qml_module', 'qt_target_qml_sources')) {
            $idx = 0
            while (($hit = $body.IndexOf($cmd, $idx)) -ge 0) {
                $open = $body.IndexOf('(', $hit)
                $block = Get-ParenBlock $body $open
                if ($block) {
                    $registrations += [pscustomobject]@{
                        Kind = 'function'
                        Name = $name
                        Target = (Get-FirstIdent $block)
                        DefinedIn = $file.FullName
                        Tokens = (Get-QmlTokens $block)
                    }
                }
                $idx = $hit + $cmd.Length
            }
        }
        foreach ($cmd in @('qt_add_library', 'qt_add_executable')) {
            $idx = 0
            while (($hit = $body.IndexOf($cmd, $idx)) -ge 0) {
                $open = $body.IndexOf('(', $hit)
                $block = Get-ParenBlock $body $open
                if ($block) {
                    $creations += [pscustomobject]@{
                        Kind = 'function'
                        Name = $name
                        Target = (Get-FirstIdent $block)
                        DefinedIn = $file.FullName
                    }
                }
                $idx = $hit + $cmd.Length
            }
        }
    }
    $scopeText = Get-FileScopeText $text
    foreach ($cmd in @('qt_add_qml_module', 'qt_target_qml_sources')) {
        $idx = 0
        while (($hit = $scopeText.IndexOf($cmd, $idx)) -ge 0) {
            $open = $scopeText.IndexOf('(', $hit)
            $block = Get-ParenBlock $scopeText $open
            if ($block) {
                $registrations += [pscustomobject]@{
                    Kind = 'file'
                    Name = $cmd
                    Target = (Get-FirstIdent $block)
                    DefinedIn = $file.FullName
                    Tokens = (Get-QmlTokens $block)
                }
            }
            $idx = $hit + $cmd.Length
        }
    }
    foreach ($cmd in @('qt_add_library', 'qt_add_executable')) {
        $idx = 0
        while (($hit = $scopeText.IndexOf($cmd, $idx)) -ge 0) {
            $open = $scopeText.IndexOf('(', $hit)
            $block = Get-ParenBlock $scopeText $open
            if ($block) {
                $creations += [pscustomobject]@{
                    Kind = 'file'
                    Name = $cmd
                    Target = (Get-FirstIdent $block)
                    DefinedIn = $file.FullName
                }
            }
            $idx = $hit + $cmd.Length
        }
    }
}

$script:ScopeCache = @{}
function Get-CallScopes([string]$kind, [string]$name, [string]$definedIn) {
    $key = $kind + "|" + $name + "|" + $definedIn
    if ($script:ScopeCache.ContainsKey($key)) {
        return ,$script:ScopeCache[$key]
    }
    $found = New-Object System.Collections.Generic.List[string]
    if ($kind -eq 'file') {
        if ($definedIn -like '*.cmake') {
            $leaf = Split-Path $definedIn -Leaf
            if ($rootText -notmatch [regex]::Escape($leaf)) {
                Add-Fail ("{0} is at file scope but the root CMakeLists does not include it" -f $definedIn)
            } else {
                $found.Add($RepoRoot)
            }
        } else {
            $found.Add((Split-Path $definedIn -Parent))
        }
    } else {
        $callers = @()
        foreach ($file in $files) {
            $body = Strip-CmakeComments (Get-Content $file.FullName -Raw)
            $fileScope = Get-FileScopeText $body
            if ($fileScope -match ('(?m)^\s*' + [regex]::Escape($name) + '\s*\(')) {
                $callers += $file.FullName
            }
        }
        if ($callers.Count -eq 0) {
            Add-Fail ("{0} is never called" -f $name)
        }
        foreach ($caller in $callers) {
            if ($caller -eq $rootLists) {
                $found.Add($RepoRoot)
            } elseif ($caller -like '*.cmake') {
                Add-Fail ("{0} is called from {1}, not from a CMakeLists directory" -f $name, $caller)
            } else {
                $found.Add((Split-Path $caller -Parent))
            }
        }
    }
    $script:ScopeCache[$key] = $found
    return ,$found
}

$rootText = Strip-CmakeComments (Get-Content $rootLists -Raw)
foreach ($reg in $registrations) {
    $scopes = @(Get-CallScopes $reg.Kind $reg.Name $reg.DefinedIn)
    foreach ($scope in $scopes) {
        if (-not $scope) { continue }
        foreach ($token in @($reg.Tokens)) {
            if (-not $token) { continue }
            $abs = Resolve-QmlPath $token $scope
            if (Test-RelativeHasDotDot $scope $abs) {
                Add-Fail ("qmlcache path escapes {0}: {1}" -f $scope, $token)
            }
        }
    }
    if (-not $reg.Target) { continue }
    $createNorm = New-Object System.Collections.Generic.List[string]
    foreach ($cr in $creations) {
        if ($cr.Target -ne $reg.Target) { continue }
        foreach ($made in @(Get-CallScopes $cr.Kind $cr.Name $cr.DefinedIn)) {
            if ($made) { [void]$createNorm.Add((Norm-Dir $made)) }
        }
    }
    if ($createNorm.Count -eq 0) { continue }
    foreach ($scope in $scopes) {
        if (-not $scope) { continue }
        $n = Norm-Dir $scope
        if (-not $createNorm.Contains($n)) {
            Add-Fail ("qml module {0} is registered from {1} but its library is created in another directory. qmlcachegen then cycles the cache .cpp through a tooling target" -f $reg.Target, $scope)
        }
    }
}

$regFile = Join-Path $RepoRoot "client\cmake\TpRootQmlModules.cmake"
if (-not (Test-Path $regFile)) {
    Add-Fail "client/cmake/TpRootQmlModules.cmake is missing"
} else {
    $regText = Get-Content $regFile -Raw
    $rootRaw = Get-Content $rootLists -Raw
    if ($rootRaw -notmatch 'tp_register_client_qml_modules\s*\(') {
        Add-Fail "root CMakeLists does not call tp_register_client_qml_modules"
    }
    $clientAt = $rootRaw.IndexOf('add_subdirectory(client)')
    $regAt = $rootRaw.IndexOf('tp_register_client_qml_modules')
    $testsAt = $rootRaw.IndexOf('add_subdirectory(client/tests)')
    if ($clientAt -lt 0 -or $regAt -lt 0 -or $clientAt -gt $regAt) {
        Add-Fail "tp_register_client_qml_modules must run after add_subdirectory(client)"
    }
    if ($testsAt -lt 0 -or $regAt -gt $testsAt) {
        Add-Fail "client/tests must be added after tp_register_client_qml_modules"
    }
    $aliases = @{
        "FlightRouteMap.qml" = "qml/travel/FlightRouteMap.qml"
        "OnboardingOverlay.qml" = "qml/onboarding/OnboardingOverlay.qml"
        "UpdateDialog.qml" = "qml/update/UpdateDialog.qml"
        "TravelItemSheet.qml" = "qml/travel/TravelItemSheet.qml"
        "TripEmptyPlate.qml" = "qml/trip/TripEmptyPlate.qml"
        "TripSelectSheet.qml" = "qml/trip/TripSelectSheet.qml"
        "TripCreateSheet.qml" = "qml/trip/TripCreateSheet.qml"
        "AboutSheet.qml" = "qml/trip/AboutSheet.qml"
        "ContestedFieldSheet.qml" = "qml/conflict/ContestedFieldSheet.qml"
    }
    foreach ($fileName in $aliases.Keys) {
        $alias = $aliases[$fileName]
        if ($regText -notlike ("*" + $fileName + "*")) {
            Add-Fail ("registration file does not name " + $fileName)
        }
        if ($regText -notlike ("*" + $alias + "*")) {
            Add-Fail ("registration file does not keep alias " + $alias)
        }
    }
}

# TravelItemSection and TravelItemCard are types in the TripPlanner module,
# which app/CMakeLists.txt owns. A cross-directory qt_target_qml_sources call
# cycles. A hard link under app/qml/components is the same file, the qrc path
# stays qml/components/, and the bytes stay in features/travel/qml.
$appLists = Join-Path $RepoRoot "app\CMakeLists.txt"
$appText = Get-Content $appLists -Raw
$ignoreText = Get-Content (Join-Path $RepoRoot ".gitignore") -Raw
if ($appText -notmatch 'file\s*\(\s*CREATE_LINK') {
    Add-Fail "app/CMakeLists.txt does not CREATE_LINK the travel shell QML into the module"
}
foreach ($pair in @(
    @{ Src = "features/travel/qml/TravelItemSection.qml"; Dest = "qml/components/TravelItemSection.qml"; Ignore = "/app/qml/components/TravelItemSection.qml" },
    @{ Src = "features/travel/qml/TravelItemCard.qml"; Dest = "qml/components/TravelItemCard.qml"; Ignore = "/app/qml/components/TravelItemCard.qml" }
)) {
    if ($appText -notlike ("*" + $pair.Src + "*")) {
        Add-Fail ("app/CMakeLists.txt does not link " + $pair.Src)
    }
    if ($appText -notlike ("*" + $pair.Dest + "*")) {
        Add-Fail ("app/CMakeLists.txt does not list " + $pair.Dest)
    }
    if ($ignoreText -notlike ("*" + $pair.Ignore + "*")) {
        Add-Fail (".gitignore does not ignore " + $pair.Ignore)
    }
}

if ($script:Failures.Count -gt 0) {
    Write-Host "FAIL qmlcache-paths"
    foreach ($f in $script:Failures) { Write-Host ("  " + $f) }
    exit 1
}
Write-Host "PASS qmlcache-paths"
exit 0
