# ASCII only. Windows PowerShell 5.1 reads a BOM-less file as ANSI.
#
# One Qt kit list, used by tools/local-gate.ps1, tools/verify-ui.ps1, and
# tools/toolchain.ps1. The house PC keeps the 6.11.1 msvc2022_64 kit under
# D:\SDKs\Qt; C:\Qt is the docs/CI default and the aqtinstall target.
# Prefer the house kit when it exists so a build tree whose qt.conf was
# written against D:\SDKs is not checked against C:\Qt and failed.
$TpQtKitCandidates = @(
    "D:\SDKs\Qt\6.11.1\msvc2022_64",
    "C:\Qt\6.11.1\msvc2022_64"
)

function Test-TpQtConfig([string]$Prefix) {
    if (-not $Prefix) { return $false }
    $cfg = Join-Path $Prefix "lib\cmake\Qt6\Qt6Config.cmake"
    return (Test-Path -LiteralPath $cfg)
}

# Resolve the kit every gate uses. An explicit -Preferred path wins when it
# is a real kit (so a caller can pin one). Otherwise the first candidate
# that has Qt6Config.cmake wins. An empty result means no kit is installed;
# toolchain.ps1 may aqtinstall into C:\Qt.
function Resolve-TpQtPrefix {
    param([string]$Preferred = "")
    if ($Preferred -and (Test-TpQtConfig $Preferred)) { return $Preferred }
    if ($env:QT_ROOT_DIR -and (Test-TpQtConfig $env:QT_ROOT_DIR)) { return $env:QT_ROOT_DIR }
    foreach ($cand in $TpQtKitCandidates) {
        if (Test-TpQtConfig $cand) { return $cand }
    }
    return $Preferred
}
