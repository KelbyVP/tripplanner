# PSModulePath edition pin. Dot-source this; it defines functions only.
#
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI.
#
# WHY THIS EXISTS
#
# PSModulePath is inherited, and PowerShell 7 prepends its own module
# directories to it for every child process it starts. When verify-ui.ps1 runs
# as a child of a pwsh 7 shell - which is how CLAUDE.md rule 4 says to run every
# shell command - Windows PowerShell 5.1 resolves Microsoft.PowerShell.Utility
# to the 7.0.0.0 manifest under C:\Program Files\PowerShell\7\Modules instead of
# its own 3.1.0.0 one. That manifest declares a cmdlet set backed by 7.x
# assemblies 5.1 cannot load, so part of Utility simply is not there:
# Get-FileHash stops existing. The gate died at the artwork manifest sha256
# check with "The term 'Get-FileHash' is not recognized", which reads like a
# missing tool and is really a hijacked module path.
#
# This is the same class of defect as the Qt runtime pin in verify-ui.ps1 step
# 5c: an ambient environment variable deciding which build of a dependency the
# gate loads. The answer is the same - pin it, do not inherit it.
#
# The pin keeps this edition's own $PSHOME\Modules first and drops every module
# directory belonging to the other edition. Note that "\WindowsPowerShell\" does
# not contain the path segment "\PowerShell\", so the two tests below are
# genuinely disjoint; a substring match on "PowerShell" would delete all six
# entries and leave the gate with no modules at all.

function Test-TpForeignModuleDir {
    param(
        [Parameter(Mandatory = $true)][AllowEmptyString()][string]$Path,
        [Parameter(Mandatory = $true)][bool]$DesktopEdition
    )
    $p = "\" + $Path.Trim("\") + "\"
    if ($DesktopEdition) { return [bool]($p -imatch '\\PowerShell\\') }
    return [bool]($p -imatch '\\WindowsPowerShell\\')
}

function Get-TpPinnedModulePath {
    param(
        [Parameter(Mandatory = $true)][AllowEmptyString()][string]$Current,
        [Parameter(Mandatory = $true)][string]$PsHomePath
    )
    $desktop = [bool]($PsHomePath -imatch '\\WindowsPowerShell\\')
    $own = (Join-Path $PsHomePath "Modules").TrimEnd("\")
    $keep = @($own)
    foreach ($raw in ($Current -split ';')) {
        $entry = $raw.Trim()
        if ($entry -eq "") { continue }
        $entry = $entry.TrimEnd("\")
        if ($entry -eq "") { continue }
        $seen = $false
        foreach ($k in $keep) { if ($k -ieq $entry) { $seen = $true; break } }
        if ($seen) { continue }
        if (Test-TpForeignModuleDir -Path $entry -DesktopEdition $desktop) { continue }
        $keep += $entry
    }
    return ($keep -join ';')
}

function Set-TpModulePathPin {
    $env:PSModulePath = Get-TpPinnedModulePath -Current $env:PSModulePath -PsHomePath $PSHOME
}
