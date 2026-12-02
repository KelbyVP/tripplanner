# Dot-sourced by tools/verify-ui.ps1. Runs in that script's scope.
# ASCII ONLY. Windows PowerShell 5.1 reads a BOM-less file as ANSI, so a
# UTF-8 em dash decodes to a curly quote that terminates a string early.
# Do not exit 0 from here: that would end the orchestrator on the success path.

# 5) Configure + build
$BuildDir = Join-Path $RepoRoot "_work/build"
# VsDevCmd: Dad desk has VS 18 Community; GitHub windows-2022 runners ship
# VS 2022 Enterprise/BuildTools. Prefer the first existing path so CI and
# local gates share one script without weakening the missing-tool FAIL.
$VsDevCandidates = @(
    "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
)
$VsDev = $null
foreach ($cand in $VsDevCandidates) {
    if (Test-Path $cand) { $VsDev = $cand; break }
}
if (-not $VsDev) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $installPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($installPath) {
            $cand = Join-Path $installPath.Trim() "Common7\Tools\VsDevCmd.bat"
            if (Test-Path $cand) { $VsDev = $cand }
        }
    }
}
if (-not $VsDev) {
    Write-Host "FAIL missing VsDevCmd (tried:)"
    foreach ($cand in $VsDevCandidates) { Write-Host "  $cand" }
    Write-Host "  (plus vswhere if present)"
    exit 1
}
Write-Host ("VsDevCmd: " + $VsDev)

# Ninja: Dad desk has D:\SDKs\Qt\Tools\Ninja (C:\Qt may be empty); GitHub
# windows-2022 has neither Qt tree. Prefer NINJA/NINJA_EXE, then known dirs,
# then PATH / where.exe so CI and local gates share one script.
$NinjaDir = $null
$NinjaTried = [System.Collections.Generic.List[string]]::new()
foreach ($envName in @("NINJA_EXE", "NINJA")) {
    $hint = [Environment]::GetEnvironmentVariable($envName)
    if (-not $hint) { continue }
    $hint = $hint.Trim().Trim('"')
    $NinjaTried.Add("env:$envName=$hint") | Out-Null
    if ((Test-Path -LiteralPath $hint -PathType Leaf) -and ([IO.Path]::GetFileName($hint) -ieq "ninja.exe")) {
        $NinjaDir = [IO.Path]::GetDirectoryName((Resolve-Path -LiteralPath $hint).Path)
        break
    }
    $exe = Join-Path $hint "ninja.exe"
    if (Test-Path -LiteralPath $exe) {
        $NinjaDir = (Resolve-Path -LiteralPath $hint).Path
        break
    }
}
if (-not $NinjaDir) {
    $NinjaCandidates = @(
        "C:\Qt\Tools\Ninja",
        "D:\SDKs\Qt\Tools\Ninja",
        "C:\Program Files\CMake\bin",
        "C:\ProgramData\chocolatey\bin",
        "C:\Program Files\Ninja",
        "C:\Program Files (x86)\Ninja"
    )
    foreach ($cand in $NinjaCandidates) {
        $NinjaTried.Add($cand) | Out-Null
        if (Test-Path (Join-Path $cand "ninja.exe")) { $NinjaDir = $cand; break }
    }
}
if (-not $NinjaDir) {
    $cmd = Get-Command ninja -ErrorAction SilentlyContinue
    if ($cmd -and $cmd.Source -and (Test-Path -LiteralPath $cmd.Source)) {
        $NinjaTried.Add("Get-Command=$($cmd.Source)") | Out-Null
        $NinjaDir = [IO.Path]::GetDirectoryName($cmd.Source)
    }
}
if (-not $NinjaDir) {
    $whereOut = & where.exe ninja 2>$null | Select-Object -First 1
    if ($whereOut -and (Test-Path -LiteralPath $whereOut)) {
        $NinjaTried.Add("where.exe=$whereOut") | Out-Null
        $NinjaDir = [IO.Path]::GetDirectoryName($whereOut)
    }
}
if (-not $NinjaDir) {
    # CI runners (and a bare desk) may have no Qt/choco ninja. Fetch a pinned
    # portable build into _work once so cmake -G Ninja can run without a
    # workflow-scoped chocolatey install step.
    $portableDir = Join-Path $RepoRoot "_work/tools/ninja"
    $portableExe = Join-Path $portableDir "ninja.exe"
    $NinjaTried.Add("portable=$portableExe") | Out-Null
    if (-not (Test-Path -LiteralPath $portableExe)) {
        $zipUrl = "https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip"
        $zipPath = Join-Path $env:TEMP ("tp-ninja-win-" + [guid]::NewGuid().ToString("N").Substring(0, 8) + ".zip")
        Write-Host "Ninja: downloading portable $zipUrl"
        try {
            Invoke-WebRequest -Uri $zipUrl -OutFile $zipPath -UseBasicParsing
            New-Item -ItemType Directory -Force -Path $portableDir | Out-Null
            Expand-Archive -Path $zipPath -DestinationPath $portableDir -Force
        } catch {
            Write-Host ("FAIL ninja portable download: " + $_.Exception.Message)
        } finally {
            if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force -ErrorAction SilentlyContinue }
        }
    }
    if (Test-Path -LiteralPath $portableExe) {
        $NinjaDir = $portableDir
    }
}
if (-not $NinjaDir) {
    Write-Host "FAIL missing ninja.exe (tried:)"
    foreach ($cand in $NinjaTried) { Write-Host "  $cand" }
    Write-Host "  (plus Get-Command / where.exe if present)"
    exit 1
}
Write-Host ("Ninja: " + (Join-Path $NinjaDir "ninja.exe"))

# Qt kit: default C:\Qt\6.11.1\msvc2022_64 matches Dad desk. GitHub
# windows-2022 has no Qt tree. Prefer an existing kit (param, env, known
# dirs), else aqtinstall into C:\Qt so CMAKE_PREFIX_PATH stays on the pin
# without a workflow-scoped install step. aqtinstall 3.3.x cannot resolve
# Qt 6.11 Windows archives (repo layout change); pin a known-good commit.
function Test-TpQtConfig([string]$Prefix) {
    if (-not $Prefix) { return $false }
    $cfg = Join-Path $Prefix "lib\cmake\Qt6\Qt6Config.cmake"
    return (Test-Path -LiteralPath $cfg)
}
$QtTried = [System.Collections.Generic.List[string]]::new()
$QtTried.Add("param=$QtPrefix") | Out-Null
if (-not (Test-TpQtConfig $QtPrefix)) {
    foreach ($envName in @("CMAKE_PREFIX_PATH", "QT_ROOT", "QTDIR")) {
        $hint = [Environment]::GetEnvironmentVariable($envName)
        if (-not $hint) { continue }
        foreach ($part in ($hint -split ';')) {
            $part = $part.Trim().Trim('"')
            if (-not $part) { continue }
            $QtTried.Add("env:$envName=$part") | Out-Null
            if (Test-TpQtConfig $part) { $QtPrefix = $part; break }
        }
        if (Test-TpQtConfig $QtPrefix) { break }
    }
}
if (-not (Test-TpQtConfig $QtPrefix)) {
    foreach ($cand in @(
        "C:\Qt\6.11.1\msvc2022_64",
        "D:\SDKs\Qt\6.11.1\msvc2022_64"
    )) {
        $QtTried.Add($cand) | Out-Null
        if (Test-TpQtConfig $cand) { $QtPrefix = $cand; break }
    }
}
if (-not (Test-TpQtConfig $QtPrefix)) {
    # CI runners (and a bare desk) may have no Qt kit. Install the pinned
    # 6.11.1 msvc2022_64 desktop archives plus multimedia/shadertools/imageformats into
    # C:\Qt so the default CMAKE_PREFIX_PATH matches Dad and docs.
    $qtOut = "C:\Qt"
    $QtPrefix = Join-Path $qtOut "6.11.1\msvc2022_64"
    $QtTried.Add("aqt=$QtPrefix") | Out-Null
    $aqtPin = "git+https://github.com/miurahr/aqtinstall.git@16db45a70b5905ad596941b223469bc86a56901e"
    $py = $null
    $cmdPy = Get-Command python -ErrorAction SilentlyContinue
    if ($cmdPy -and $cmdPy.Source) { $py = $cmdPy.Source }
    if (-not $py) {
        $cmdPy3 = Get-Command py -ErrorAction SilentlyContinue
        if ($cmdPy3 -and $cmdPy3.Source) { $py = $cmdPy3.Source }
    }
    if (-not $py) {
        Write-Host "FAIL missing python (needed to aqtinstall Qt for CI)"
        foreach ($cand in $QtTried) { Write-Host "  $cand" }
        exit 1
    }
    Write-Host "Qt: downloading 6.11.1 win64_msvc2022_64 via aqt into $qtOut"
    $pipArgs = @("-m", "pip", "install", "--upgrade", $aqtPin)
    if ($py -like "*\py.exe" -or (Split-Path -Leaf $py) -ieq "py.exe") {
        & $py -3 @pipArgs
    } else {
        & $py @pipArgs
    }
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FAIL aqtinstall pip install"
        exit 1
    }
    # py7zr races on some Qt 6.11 Windows archives (Bad7zFile include/QtSvg).
    # Prefer an external 7-Zip extractor, then retry a few times with a clean
    # destination so a partial kit does not poison the next attempt.
    $seven = $null
    foreach ($name7 in @("7z", "7za")) {
        $cmd7 = Get-Command $name7 -ErrorAction SilentlyContinue
        if ($cmd7 -and $cmd7.Source) { $seven = $cmd7.Source; break }
    }
    if (-not $seven) {
        $choco7 = Get-Command choco -ErrorAction SilentlyContinue
        if ($choco7 -and $choco7.Source) {
            Write-Host "Qt: installing 7zip.portable via chocolatey for aqt --external"
            & $choco7.Source install 7zip.portable -y --no-progress
            $env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User")
            foreach ($name7 in @("7z", "7za")) {
                $cmd7 = Get-Command $name7 -ErrorAction SilentlyContinue
                if ($cmd7 -and $cmd7.Source) { $seven = $cmd7.Source; break }
            }
            if (-not $seven) {
                foreach ($cand7 in @(
                    "C:\ProgramData\chocolatey\bin\7z.exe",
                    "C:\Program Files\7-Zip\7z.exe"
                )) {
                    if (Test-Path -LiteralPath $cand7) { $seven = $cand7; break }
                }
            }
        }
    }
    if ($seven) {
        Write-Host ("Qt: aqt --external " + $seven)
    } else {
        Write-Host "Qt: NOTE no 7z on PATH; aqt will use py7zr (flaky on 6.11)"
    }
    $aqtOk = $false
    for ($attempt = 1; $attempt -le 3; $attempt++) {
        if (Test-Path -LiteralPath $QtPrefix) {
            Write-Host ("Qt: clearing partial kit before attempt " + $attempt)
            Remove-Item -LiteralPath $QtPrefix -Recurse -Force -ErrorAction SilentlyContinue
        }
        $aqtArgs = @(
            "-m", "aqt", "install-qt",
            "windows", "desktop", "6.11.1", "win64_msvc2022_64",
            "-O", $qtOut,
            "-m", "qtmultimedia", "qtshadertools", "qtimageformats"
        )
        if ($seven) { $aqtArgs += @("--external", $seven) }
        Write-Host ("Qt: aqt install-qt attempt " + $attempt + "/3")
        if ($py -like "*\py.exe" -or (Split-Path -Leaf $py) -ieq "py.exe") {
            & $py -3 @aqtArgs
        } else {
            & $py @aqtArgs
        }
        $aqtExit = $LASTEXITCODE
        if ($aqtExit -eq 0 -and (Test-TpQtConfig $QtPrefix)) {
            $aqtOk = $true
            break
        }
        Write-Host ("NOTE aqt install-qt attempt " + $attempt + " failed (exit " + $aqtExit + ")")
        Start-Sleep -Seconds 5
    }
    if (-not $aqtOk) {
        Write-Host "FAIL aqt install-qt"
        exit 1
    }
}
if (-not (Test-TpQtConfig $QtPrefix)) {
    Write-Host "FAIL missing Qt6Config.cmake (tried:)"
    foreach ($cand in $QtTried) { Write-Host "  $cand" }
    Write-Host "  (plus aqtinstall into C:\Qt\6.11.1\msvc2022_64 if reached)"
    exit 1
}
Write-Host ("Qt kit resolved: " + $QtPrefix)

