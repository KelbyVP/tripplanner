# Dot-sourced by tools/verify-ui.ps1. Runs in that script's scope.
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a
# UTF-8 em dash decodes to a curly quote that terminates a string early.
# Do not exit 0 from here: that would end the orchestrator on the success path.

$configure = @"
call "$VsDev" -arch=amd64 -host_arch=amd64 >nul
set PATH=$NinjaDir;%PATH%
cmake -S "$RepoRoot" -B "$BuildDir" -G Ninja -DCMAKE_BUILD_TYPE=$Config -DCMAKE_PREFIX_PATH="$QtPrefix" -DCMAKE_MAKE_PROGRAM="$NinjaDir\ninja.exe"
if errorlevel 1 exit /b 1
cmake --build "$BuildDir" --config $Config
if errorlevel 1 exit /b 1
"@
$cmdPath = Join-Path $env:TEMP "tp-verify-ui-build.cmd"
$TempFiles += $cmdPath
Set-Content -Path $cmdPath -Value $configure -Encoding ASCII
Invoke-Native { cmd /c $cmdPath }
if ($LASTEXITCODE -ne 0) {
    Write-Host "FAIL build"
    Remove-TempFiles
    exit 1
}
Write-Host "PASS build"

# 5b) qmllint. The QML module declares its DEPENDENCIES, so qmllint can resolve
# every Controls type. A warning fails the target, and the target fails the gate.
$lint = @"
call "$VsDev" -arch=amd64 -host_arch=amd64 >nul
set PATH=$NinjaDir;%PATH%
cmake --build "$BuildDir" --target all_qmllint
if errorlevel 1 exit /b 1
"@
$lintPath = Join-Path $env:TEMP "tp-verify-ui-qmllint.cmd"
$TempFiles += $lintPath
Set-Content -Path $lintPath -Value $lint -Encoding ASCII
Invoke-Native { cmd /c $lintPath }
if ($LASTEXITCODE -ne 0) { Write-Fail "qmllint" }
Write-Host "PASS qmllint"

$exe = Join-Path $BuildDir "TripPlannerApp.exe"
if (-not (Test-Path $exe)) {
    $exe = Join-Path $BuildDir "$Config\TripPlannerApp.exe"
}
if (-not (Test-Path $exe)) { Write-Fail "missing exe" }
Write-Host "PASS exe-present"

# 5c) Qt runtime pin. Explorer launches the raw build-tree exe. Without a
# local runtime, ambient PATH can load Perforce 6.5.3 or another C:\Qt kit.
# Invoke with -File so the child exit code reaches LASTEXITCODE.
$runtimeScript = Join-Path $ClientTools "check-qt-runtime.ps1"
Invoke-Native {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $runtimeScript -Exe $exe -QtPrefix $QtPrefix
}
if ($LASTEXITCODE -ne 0) { Write-Fail "qt-runtime" }

$shortcutScript = Join-Path $ClientTools "repair-start-menu-shortcut.ps1"
if (Test-Path $shortcutScript) {
    # -Exe is not optional here. Without it the shortcut writer resolved its own
    # build tree, found client/_work/build, and pinned the Start Menu tile to a
    # binary this gate never built - while printing PASS.
    Invoke-Native {
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $shortcutScript -QtPrefix $QtPrefix -Exe $exe
    }
    if ($LASTEXITCODE -ne 0) { Write-Fail "start-menu-shortcut" }
    Write-Host "PASS start-menu-shortcut"
}

# 6) Test build. A separate build tree, because the coverage tool needs PDBs and
# unoptimized code. The Release app tree above carries neither.
    $TestBuildDir = Join-Path $RepoRoot "_work/build-tests"
$testBuild = @"
call "$VsDev" -arch=amd64 -host_arch=amd64 >nul
set PATH=$NinjaDir;%PATH%
cmake -S "$RepoRoot" -B "$TestBuildDir" -G Ninja -DCMAKE_BUILD_TYPE=$TestConfig -DTP_BUILD_TESTS=ON -DCMAKE_PREFIX_PATH="$QtPrefix" -DCMAKE_MAKE_PROGRAM="$NinjaDir\ninja.exe"
if errorlevel 1 exit /b 1
cmake --build "$TestBuildDir"
if errorlevel 1 exit /b 1
"@
$testCmdPath = Join-Path $env:TEMP "tp-verify-ui-testbuild.cmd"
$TempFiles += $testCmdPath
Set-Content -Path $testCmdPath -Value $testBuild -Encoding ASCII
Invoke-Native { cmd /c $testCmdPath }
if ($LASTEXITCODE -ne 0) { Write-Fail "test build" }
Write-Host "PASS test-build"

# 6b) Width-class matrix (TDD 01 step 3.12, gap S32). This gate used to exercise
# one form factor. The matrix suite drives the shell at every class app-spec 3.1
# names and at 200 percent text scale, and the checker cross-checks the classes
# it covers against the normative table in kit/LayoutCatalogue.cpp, so a class
# cannot leave the matrix quietly. -SelfTest runs its own rejection cases first.
$widthCheck = Join-Path $ClientTools "width_class_check.ps1"
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $widthCheck -SelfTest }
if ($LASTEXITCODE -ne 0) { Write-Fail "width class checker failed its own cases" }
Invoke-Native {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $widthCheck `
        -RepoRoot $RepoRoot -TestBuildDir $TestBuildDir -CTestExe $CTestExe
}
if ($LASTEXITCODE -ne 0) { Write-Fail "width-class-matrix" }

# 6c) Text-scale routing (app-spec 2.3, gap S31, defect D-7). The matrix above
# proves the type it can see doubles at 200 percent. This step proves no shipped
# QML file opted a label out with a literal size, on a screen the matrix does not
# happen to have open. -SelfTest runs its own rejection cases first.
$textScaleCheck = Join-Path $ClientTools "text_scale_check.ps1"
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $textScaleCheck -SelfTest }
if ($LASTEXITCODE -ne 0) { Write-Fail "text scale checker failed its own cases" }
Invoke-Native { & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $textScaleCheck -RepoRoot $RepoRoot }
if ($LASTEXITCODE -ne 0) { Write-Fail "text-scale" }

