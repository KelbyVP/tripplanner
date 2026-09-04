# TDD 01 step 3.12, gap S32. The client gate exercised one form factor.
#
# This step runs the width-class matrix (app/tests/qml-matrix) as a named gate
# step, and cross-checks the classes that matrix covers against the normative
# breakpoint table in kit/LayoutCatalogue.cpp. A class added to the table and
# left out of the matrix fails here; so does a matrix tag the table does not
# declare. Without that cross-check the matrix could quietly shrink to one
# width, which is the state this step exists to end.
#
# ASCII only, same reason as tools/verify.ps1.
#
# -SelfTest runs the rejection cases first, because a gate whose rejections are
# never exercised is a gate nobody has seen work.
param(
    [switch]$SelfTest,
    [string]$RepoRoot = (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)),
    [string]$TestBuildDir = "",
    [string]$CTestExe = "C:\Program Files\CMake\bin\ctest.exe"
)

$ErrorActionPreference = "Stop"

function Get-TpSizeClasses {
    param([string]$Text)
    $out = New-Object System.Collections.Generic.List[string]
    foreach ($m in [regex]::Matches($Text, 'sizeClass\s*=\s*QStringLiteral\("([^"]+)"\)')) {
        $value = $m.Groups[1].Value
        if (-not $out.Contains($value)) { $out.Add($value) | Out-Null }
    }
    return , $out.ToArray()
}

function Get-TpMatrixTags {
    param([string]$Text)
    $out = New-Object System.Collections.Generic.List[string]
    foreach ($m in [regex]::Matches($Text, 'tag:\s*"([^"]+)"')) {
        $value = $m.Groups[1].Value
        if (-not $out.Contains($value)) { $out.Add($value) | Out-Null }
    }
    return , $out.ToArray()
}

# Returns $null when the matrix covers the table exactly, else the reason.
function Test-TpMatrixCovers {
    param([string[]]$Classes, [string[]]$Tags)
    if (-not $Classes -or $Classes.Count -eq 0) {
        return "LayoutCatalogue.cpp declared no size class"
    }
    if (-not $Tags -or $Tags.Count -eq 0) {
        return "the width matrix declared no class tag"
    }
    $missing = @($Classes | Where-Object { $Tags -notcontains $_ })
    if ($missing.Count -gt 0) {
        return ("width matrix covers no case for: " + ($missing -join ", "))
    }
    $extra = @($Tags | Where-Object { $Classes -notcontains $_ })
    if ($extra.Count -gt 0) {
        return ("width matrix names a class the table does not declare: " + ($extra -join ", "))
    }
    return $null
}

if ($SelfTest) {
    $table = @'
    compact.sizeClass = QStringLiteral("compact");
    medium.sizeClass = QStringLiteral("medium");
    expanded.sizeClass = QStringLiteral("expanded");
'@
    $classes = Get-TpSizeClasses -Text $table
    if ($classes.Count -ne 3) { Write-Host "FAIL self-test: class parse"; exit 1 }

    $whole = 'tag: "compact", tag: "medium", tag: "expanded"'
    if ((Test-TpMatrixCovers -Classes $classes -Tags (Get-TpMatrixTags -Text $whole)) -ne $null) {
        Write-Host "FAIL self-test: a complete matrix was rejected"
        exit 1
    }

    $short = 'tag: "compact"'
    if ((Test-TpMatrixCovers -Classes $classes -Tags (Get-TpMatrixTags -Text $short)) -eq $null) {
        Write-Host "FAIL self-test: a one-form-factor matrix was accepted"
        exit 1
    }

    $strange = 'tag: "compact", tag: "medium", tag: "expanded", tag: "huge"'
    if ((Test-TpMatrixCovers -Classes $classes -Tags (Get-TpMatrixTags -Text $strange)) -eq $null) {
        Write-Host "FAIL self-test: an undeclared class was accepted"
        exit 1
    }

    if ((Test-TpMatrixCovers -Classes @() -Tags @("compact")) -eq $null) {
        Write-Host "FAIL self-test: an empty table was accepted"
        exit 1
    }
    if ((Test-TpMatrixCovers -Classes $classes -Tags @()) -eq $null) {
        Write-Host "FAIL self-test: an empty matrix was accepted"
        exit 1
    }

    Write-Host "PASS width-class-check self-test"
    exit 0
}

$tablePath = Join-Path $RepoRoot "kit\LayoutCatalogue.cpp"
$matrixPath = Join-Path $RepoRoot "app\tests\qml-matrix\tst_width_matrix.qml"
foreach ($p in @($tablePath, $matrixPath)) {
    if (-not (Test-Path $p)) {
        Write-Host ("FAIL width-class-matrix: missing " + $p)
        exit 1
    }
}

$classes = Get-TpSizeClasses -Text (Get-Content -Raw -Path $tablePath)
$tags = Get-TpMatrixTags -Text (Get-Content -Raw -Path $matrixPath)
$why = Test-TpMatrixCovers -Classes $classes -Tags $tags
if ($why -ne $null) {
    Write-Host ("FAIL width-class-matrix: " + $why)
    exit 1
}

if ($TestBuildDir -ne "") {
    if (-not (Test-Path $CTestExe)) {
        Write-Host ("FAIL width-class-matrix: missing ctest at " + $CTestExe)
        exit 1
    }
    # -N first: a matrix that stopped being registered would otherwise pass by
    # running nothing at all.
    $listed = & $CTestExe --test-dir $TestBuildDir -N -R "tst_qml_width_matrix" 2>&1
    if ($LASTEXITCODE -ne 0 -or ($listed -join "`n") -notmatch "tst_qml_width_matrix") {
        Write-Host "FAIL width-class-matrix: tst_qml_width_matrix is not a registered test"
        exit 1
    }
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & $CTestExe --test-dir $TestBuildDir -R "tst_qml_width_matrix" --output-on-failure
    $code = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    if ($code -ne 0) {
        Write-Host "FAIL width-class-matrix: the matrix suite failed"
        exit 1
    }
}

Write-Host ("PASS width-class-matrix " + ($classes -join " "))
exit 0
