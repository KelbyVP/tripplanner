# app-spec 2.3, gap S31, defect D-7. Type must reach 200 percent.
#
# The width matrix asserts that the type the shell paints doubles when the
# user's text scale doubles. That assertion holds only while every shipped
# font size is a live binding on Viewport's scale, and a literal
# `font.pixelSize: 14` added later would silently opt one label out again -
# on a screen the matrix does not happen to have open.
#
# So this step sweeps every shipped QML file for a font size that is not
# routed through Theme.sp(), and fails naming the file and line. Test QML is
# out of scope: a test that pins a literal size is asserting, not painting.
#
# ASCII only, same reason as tools/verify.ps1.
#
# -SelfTest runs the rejection cases first, because a gate whose rejections
# are never exercised is a gate nobody has seen work.
param(
    [switch]$SelfTest,
    [string]$RepoRoot = (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
)

$ErrorActionPreference = "Stop"

# A cited exemption. Each entry is a repo-relative path plus the reason it may
# hold a literal size. Empty today, and Test-TpTextScaleRot fails on an entry
# that no longer names an offending file, so the list cannot rot.
$script:TextScaleAllow = @{}

# Returns the offending lines in one file's text, as "line: text".
function Get-TpUnscaledType {
    param([string]$Text)
    $out = New-Object System.Collections.Generic.List[string]
    $lines = $Text -split "`r?`n"
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $line = $lines[$i]
        if ($line -notmatch 'font\.(pixelSize|pointSize)\s*:') { continue }
        $value = ($line -split 'font\.(?:pixelSize|pointSize)\s*:', 2)[1]
        if ($value -match 'Theme\.sp\s*\(') { continue }
        $out.Add(("" + ($i + 1) + ": " + $line.Trim())) | Out-Null
    }
    return , $out.ToArray()
}

# Returns $null when every allowlist entry still names an offending file.
function Test-TpTextScaleRot {
    param([hashtable]$Allow, [string[]]$Offending)
    foreach ($k in $Allow.Keys) {
        if ($Offending -notcontains $k) {
            return ("allowlist entry no longer needs an exemption: " + $k)
        }
    }
    return $null
}

if ($SelfTest) {
    $bad = Get-TpUnscaledType -Text "        font.pixelSize: 14"
    if ($bad.Count -ne 1) { Write-Host "FAIL self-test: a literal pixelSize was accepted"; exit 1 }

    $badPoint = Get-TpUnscaledType -Text "        font.pointSize: 9"
    if ($badPoint.Count -ne 1) { Write-Host "FAIL self-test: a literal pointSize was accepted"; exit 1 }

    $good = Get-TpUnscaledType -Text "        font.pixelSize: Theme.sp(14)"
    if ($good.Count -ne 0) { Write-Host "FAIL self-test: a routed size was rejected"; exit 1 }

    $cond = Get-TpUnscaledType -Text "        font.pixelSize: big ? Theme.sp(16) : Theme.sp(12)"
    if ($cond.Count -ne 0) { Write-Host "FAIL self-test: a routed conditional was rejected"; exit 1 }

    # A size named through some other helper is still unscaled.
    $other = Get-TpUnscaledType -Text "        font.pixelSize: Theme.pageMargin"
    if ($other.Count -ne 1) { Write-Host "FAIL self-test: an unrouted expression was accepted"; exit 1 }

    if ((Test-TpTextScaleRot -Allow @{ "a.qml" = "why" } -Offending @()) -eq $null) {
        Write-Host "FAIL self-test: a dead allowlist entry was accepted"
        exit 1
    }
    if ((Test-TpTextScaleRot -Allow @{ "a.qml" = "why" } -Offending @("a.qml")) -ne $null) {
        Write-Host "FAIL self-test: a live allowlist entry was rejected"
        exit 1
    }

    Write-Host "PASS text-scale-check self-test"
    exit 0
}

$roots = @(
    (Join-Path $RepoRoot "client\qml"),
    (Join-Path $RepoRoot "app\qml"),
    (Join-Path $RepoRoot "features\today\qml"),
    (Join-Path $RepoRoot "features\leave-by\qml"),
    (Join-Path $RepoRoot "features\onboarding\qml"),
    (Join-Path $RepoRoot "features\travel\qml"),
    (Join-Path $RepoRoot "features\update\qml")
)
foreach ($r in $roots) {
    if (-not (Test-Path $r)) {
        Write-Host ("FAIL text-scale: missing " + $r)
        exit 1
    }
}

$files = @()
foreach ($r in $roots) {
    $files += @(Get-ChildItem -Path $r -Recurse -Filter *.qml -File |
        Where-Object { $_.FullName -notmatch '\\\\tests\\\\' })
}
# Fail closed: a sweep that found nothing to read proves nothing.
if ($files.Count -lt 10) {
    Write-Host ("FAIL text-scale: swept only " + $files.Count + " shipped QML files")
    exit 1
}

$offenders = New-Object System.Collections.Generic.List[string]
$report = New-Object System.Collections.Generic.List[string]
$scaled = 0
foreach ($f in $files) {
    $text = Get-Content -Raw -Path $f.FullName
    $rel = $f.FullName.Substring($RepoRoot.Length).TrimStart("\")
    $scaled += ([regex]::Matches($text, 'Theme\.sp\s*\(')).Count
    $bad = Get-TpUnscaledType -Text $text
    if ($bad.Count -gt 0) {
        $offenders.Add($rel) | Out-Null
        foreach ($b in $bad) { $report.Add($rel + " " + $b) | Out-Null }
    }
}

$rot = Test-TpTextScaleRot -Allow $script:TextScaleAllow -Offending $offenders.ToArray()
if ($rot -ne $null) {
    Write-Host ("FAIL text-scale: " + $rot)
    exit 1
}

$unexcused = @($offenders | Where-Object { -not $script:TextScaleAllow.ContainsKey($_) })
if ($unexcused.Count -gt 0) {
    Write-Host "FAIL text-scale: shipped type that the user's text scale cannot reach"
    foreach ($line in $report) {
        $file = ($line -split " ", 2)[0]
        if ($script:TextScaleAllow.ContainsKey($file)) { continue }
        Write-Host ("  " + $line)
    }
    exit 1
}

# A sweep that finds no font size at all has stopped covering the screens.
if ($scaled -lt 50) {
    Write-Host ("FAIL text-scale: only " + $scaled + " scaled sizes found across " + $files.Count + " files")
    exit 1
}

Write-Host ("PASS text-scale " + $scaled + " sizes " + $files.Count + " files")
exit 0
