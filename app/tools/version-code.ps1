# ASCII only. Windows PowerShell 5.1.
# Version code comes from the math(EXPR TP_VERSION_CODE) line in CMakeLists.txt.
function Get-VersionCode {
    param(
        [Parameter(Mandatory = $true)][string]$Version,
        [Parameter(Mandatory = $true)][string]$CmakeText
    )
    $pattern = 'math\(EXPR TP_VERSION_CODE "\$\{PROJECT_VERSION_MAJOR\} \* (\d+) \+ \$\{PROJECT_VERSION_MINOR\} \* (\d+) \+ \$\{PROJECT_VERSION_PATCH\}"\)'
    if ($CmakeText -notmatch $pattern) {
        throw "version-code formula missing from CMakeLists.txt"
    }
    $majMul = [int]$Matches[1]
    $minMul = [int]$Matches[2]
    $parts = $Version.Split('.')
    if ($parts.Count -lt 2) { throw "version needs major.minor" }
    $maj = [int]$parts[0]
    $min = [int]$parts[1]
    $pat = 0
    if ($parts.Count -gt 2) { $pat = [int]$parts[2] }
    return ($maj * $majMul + $min * $minMul + $pat)
}
