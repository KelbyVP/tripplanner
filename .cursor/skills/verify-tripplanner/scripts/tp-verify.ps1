# Drive one TripPlanner desktop window for verification.
# ASCII only. Windows PowerShell 5.1 reads a BOM-less file as ANSI.
#
# Invocation (repo root):
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 launch -Page today
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 doctor
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 drive -Page today
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .cursor/skills/verify-tripplanner/scripts/tp-verify.ps1 cleanup
#
# Exit 0: the command did what it claims.
# Exit 1: the window was up and a drive assertion failed.
# Exit 2: blocked, unhealthy, or this host cannot run the app.
param(
    [Parameter(Position = 0, Mandatory = $true)]
    [ValidateSet("launch", "doctor", "drive", "cleanup")]
    [string]$Command,
    [ValidateSet("today", "ports", "pack", "money", "memories")]
    [string]$Page = "today"
)

$ErrorActionPreference = "Stop"

# Programme navy from client/tools/capture-look-lock.ps1. The sample points
# are that script's page table. Money is absent there, so a money drive
# records a screenshot and does not invent a pixel.
$script:ProgrammeNavy = "#1f3a5f"
$script:Sample = @{
    today    = @{ X = 186; Y = 886 }
    ports    = @{ X = 64;  Y = 878 }
    pack     = @{ X = 64;  Y = 878 }
    memories = @{ X = 64;  Y = 878 }
}
$script:Chord = @{
    today    = "^1"
    ports    = "^2"
    pack     = "^3"
    money    = "^4"
    memories = "^5"
}
$script:ClearedEnv = @(
    "TP_URL", "TP_ARTWORK_EMAIL", "TP_ARTWORK_PASSWORD",
    "TP_TRIP_ID", "TP_TRIP_RESERVATION", "TP_LIVE_DATE",
    "TP_PACKING_EMAIL", "TP_PACKING_PASSWORD",
    "TP_MEMORIES_EMAIL", "TP_MEMORIES_PASSWORD"
)

function Get-RepoRoot {
    $dir = $PSScriptRoot
    for ($i = 0; $i -lt 4; $i++) {
        $dir = Split-Path -Parent $dir
    }
    $marker = Join-Path $dir "app\tools\launch.ps1"
    if (-not (Test-Path -LiteralPath $marker)) {
        Write-Host "FAIL verify-tripplanner: repo root not found from $PSScriptRoot"
        exit 2
    }
    return $dir
}

function Get-VerifyRoot([string]$Repo) {
    return (Join-Path $Repo "_work\verify-tripplanner")
}

function Get-PointerPath([string]$Repo) {
    return (Join-Path (Get-VerifyRoot $Repo) "last-evidence.txt")
}

function Get-ActivePath([string]$Repo) {
    return (Join-Path (Get-VerifyRoot $Repo) "active.json")
}

function Read-LastEvidence([string]$Repo) {
    $pointer = Get-PointerPath $Repo
    if (-not (Test-Path -LiteralPath $pointer)) { return "" }
    return ((Get-Content -LiteralPath $pointer -Raw).Trim())
}

function New-EvidenceDir([string]$Repo) {
    $root = Get-VerifyRoot $Repo
    New-Item -ItemType Directory -Force -Path $root | Out-Null
    $id = "{0}-{1}" -f (Get-Date -Format "yyyyMMdd-HHmmss"), $PID
    $dir = Join-Path $root $id
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    Set-Content -LiteralPath (Get-PointerPath $Repo) -Value $dir -Encoding ascii
    return $dir
}

function Write-Log([string]$Evidence, [string]$Name, [string]$Line) {
    if (-not $Evidence) { return }
    Add-Content -LiteralPath (Join-Path $Evidence $Name) -Value $Line -Encoding ascii
}

function Stop-With([int]$Code, [string]$Line, [string]$Evidence, [string]$LogName) {
    Write-Host $Line
    Write-Log $Evidence $LogName $Line
    exit $Code
}

function Read-Active([string]$Repo) {
    $path = Get-ActivePath $Repo
    if (-not (Test-Path -LiteralPath $path)) { return $null }
    return (Get-Content -LiteralPath $path -Raw | ConvertFrom-Json)
}

function Save-Active($Record, [string]$Repo) {
    $root = Get-VerifyRoot $Repo
    New-Item -ItemType Directory -Force -Path $root | Out-Null
    $json = $Record | ConvertTo-Json -Depth 5
    $path = Get-ActivePath $Repo
    $tmp = $path + ".tmp"
    [System.IO.File]::WriteAllText($tmp, $json)
    Move-Item -LiteralPath $tmp -Destination $path -Force
}

$Repo = Get-RepoRoot
$OnWindows = ($env:OS -eq "Windows_NT")

$HostOs = [string]$env:OS
if (-not $HostOs) { $HostOs = "unset" }
$HostPlatform = [System.Environment]::OSVersion.Platform.ToString()
$Blocked = @(
    "FAIL verify-tripplanner: this host cannot drive TripPlanner."
    "The traveler-facing app is Qt Quick. Window title: Are We There Yet. Android package: com.kelbyvp.tripplanner. Activity: org.qtproject.qt.android.bindings.QtActivity."
    "The in-repo desktop harness is app/tools/launch.ps1 plus client/tools/capture-look-lock.ps1, which start _work/build/TripPlannerApp.exe (Qt 6.11.1 msvc2022_64, cmake -S . -B _work/build)."
    "This process sees OS='$HostOs' platform=$HostPlatform. TripPlannerApp.exe is a Windows binary. This script does not build it here."
    "The repo has no Maestro, Espresso, or Playwright project. .github/workflows/ci.yml runs tools/verify.ps1 and tools/verify-ui.ps1; those are not this drive."
    "adb is not used on this host. A serial that does not start with emulator- is never a target. Do not run app/tools/fetch-phone-apk.ps1 against a handset."
    "Run this same script on a Windows box that has built _work/build/TripPlannerApp.exe."
) -join [Environment]::NewLine

if (-not $OnWindows) {
    if ($Command -eq "cleanup") {
        $activePath = Get-ActivePath $Repo
        if (Test-Path -LiteralPath $activePath) {
            Remove-Item -LiteralPath $activePath -Force
        }
        $kept = Read-LastEvidence $Repo
        if ($kept) {
            $line = "PASS cleanup evidence kept at $kept"
            Write-Log $kept "cleanup.log" $line
        } else {
            $line = "PASS cleanup evidence kept at (none)"
        }
        Write-Host $line
        exit 0
    }
    if ($Command -eq "launch" -or -not (Read-LastEvidence $Repo)) {
        $evidence = New-EvidenceDir $Repo
    } else {
        $evidence = Read-LastEvidence $Repo
    }
    $log = "$Command.log"
    Stop-With 2 $Blocked $evidence $log
}

# --- Windows -----------------------------------------------------------------

function Get-BuiltExe([string]$RepoRoot) {
    . (Join-Path $RepoRoot "client\tools\app-exe-path.ps1")
    return (Get-TpAppExePath -RepoRoot $RepoRoot)
}

function Set-QtBinOnPath([string]$ExePath) {
    $exeDir = Split-Path -Parent $ExePath
    $conf = Join-Path $exeDir "qt.conf"
    if (-not (Test-Path -LiteralPath $conf)) { return }
    $prefixLine = Get-Content -LiteralPath $conf | Where-Object { $_ -match "^\s*Prefix\s*=" } | Select-Object -First 1
    if (-not $prefixLine) { return }
    $prefix = (($prefixLine -split "=", 2)[1]).Trim().Trim('"') -replace "/", "\"
    if ($prefix -and $prefix -ne ".") {
        $kitBin = Join-Path $prefix "bin"
        if (Test-Path -LiteralPath $kitBin) {
            $env:PATH = $kitBin + ";" + $env:PATH
        }
    }
}

function Clear-ChannelEnv {
    foreach ($name in $script:ClearedEnv) {
        Remove-Item -Path ("Env:" + $name) -ErrorAction SilentlyContinue
    }
}

function Get-LastDestinationState {
    $path = "HKCU:\Software\KelbyVP\TripPlanner"
    $had = $false
    $value = ""
    if (Test-Path -LiteralPath $path) {
        $prop = Get-ItemProperty -LiteralPath $path -Name "last_destination" -ErrorAction SilentlyContinue
        if ($prop -and $null -ne $prop.last_destination) {
            $had = $true
            $value = [string]$prop.last_destination
        }
    }
    return @{ Had = $had; Value = $value }
}

function Restore-LastDestination($Active) {
    if (-not $Active) { return }
    $path = "HKCU:\Software\KelbyVP\TripPlanner"
    $had = $false
    if ($Active.hadPrevious -eq $true) { $had = $true }
    if ($had) {
        if (-not (Test-Path -LiteralPath $path)) {
            New-Item -Path $path -Force | Out-Null
        }
        New-ItemProperty -LiteralPath $path -Name "last_destination" -Value ([string]$Active.previousLastDestination) -PropertyType String -Force | Out-Null
        Write-Host "PASS restored last_destination=$($Active.previousLastDestination)"
    } else {
        if (Test-Path -LiteralPath $path) {
            Remove-ItemProperty -LiteralPath $path -Name "last_destination" -ErrorAction SilentlyContinue
        }
        Write-Host "PASS removed last_destination written by this run"
    }
}

function Assert-NoForeignApp([string]$RepoRoot) {
    $ours = 0
    $active = Read-Active $RepoRoot
    if ($active -and $active.pid) { $ours = [int]$active.pid }
    $procs = @(Get-Process -Name "TripPlannerApp" -ErrorAction SilentlyContinue)
    foreach ($proc in $procs) {
        if ($ours -ne 0 -and $proc.Id -eq $ours) { continue }
        Stop-With 2 ("FAIL launch: TripPlannerApp pid {0} is already running. This run will not drive a session it did not start." -f $proc.Id) (Read-LastEvidence $RepoRoot) "launch.log"
    }
}

function Get-OurProcess($Active) {
    if (-not $Active -or -not $Active.pid) { return $null }
    $proc = Get-Process -Id ([int]$Active.pid) -ErrorAction SilentlyContinue
    if (-not $proc) { return $null }
    $proc.Refresh()
    if ($proc.HasExited) { return $null }
    if ($proc.ProcessName -ne "TripPlannerApp") { return $null }
    return $proc
}

function Initialize-WinTypes {
    if ("TpVerifyWin" -as [type]) { return }
    Add-Type -AssemblyName System.Drawing
    Add-Type -AssemblyName System.Windows.Forms
    Add-Type @"
using System;
using System.Runtime.InteropServices;
public class TpVerifyWin {
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out RECT r);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hwnd, int n);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
}
"@
    [void][TpVerifyWin]::SetProcessDPIAware()
}

function Set-AppFocus($Proc) {
    Initialize-WinTypes
    $hwnd = $Proc.MainWindowHandle
    [void][TpVerifyWin]::ShowWindow($hwnd, 9)
    [void][TpVerifyWin]::SetForegroundWindow($hwnd)
    $shell = New-Object -ComObject WScript.Shell
    [void]$shell.AppActivate($Proc.Id)
    Start-Sleep -Milliseconds 700
}

function Get-WindowShot($Proc) {
    Initialize-WinTypes
    $hwnd = $Proc.MainWindowHandle
    $rect = New-Object TpVerifyWin+RECT
    [void][TpVerifyWin]::GetWindowRect($hwnd, [ref]$rect)
    $w = $rect.Right - $rect.Left
    $h = $rect.Bottom - $rect.Top
    if ($w -le 0 -or $h -le 0) { throw "window rect is ${w}x${h}" }
    $bmp = New-Object System.Drawing.Bitmap($w, $h, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $gfx = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $gfx.GetHdc()
    $ok = [TpVerifyWin]::PrintWindow($hwnd, $hdc, 2)
    $gfx.ReleaseHdc($hdc)
    $gfx.Dispose()
    if (-not $ok) {
        $bmp.Dispose()
        throw "PrintWindow failed"
    }
    return $bmp
}

function Get-SampleHex($Bmp, [int]$X, [int]$Y) {
    if ($X -lt 0 -or $Y -lt 0 -or $X -ge $Bmp.Width -or $Y -ge $Bmp.Height) {
        throw ("sample ({0},{1}) is outside {2}x{3}" -f $X, $Y, $Bmp.Width, $Bmp.Height)
    }
    $px = $Bmp.GetPixel($X, $Y)
    return ("#{0:x2}{1:x2}{2:x2}" -f $px.R, $px.G, $px.B)
}

function Invoke-Doctor([string]$RepoRoot) {
    $evidence = Read-LastEvidence $RepoRoot
    $active = Read-Active $RepoRoot
    if (-not $active) {
        Stop-With 2 "FAIL doctor: no active verification instance. Run launch first." $evidence "doctor.log"
    }
    if (-not $evidence) { $evidence = [string]$active.evidence }
    $proc = Get-OurProcess $active
    if (-not $proc) {
        Stop-With 2 ("FAIL doctor: pid {0} is not a live TripPlannerApp." -f $active.pid) $evidence "doctor.log"
    }
    $title = ""
    for ($i = 0; $i -lt 10; $i++) {
        $proc.Refresh()
        $title = [string]$proc.MainWindowTitle
        if ($title -eq "Are We There Yet" -and $proc.MainWindowHandle -ne [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 300
    }
    if ($proc.MainWindowHandle -eq [IntPtr]::Zero) {
        Stop-With 2 "FAIL doctor: process has no main window." $evidence "doctor.log"
    }
    if ($title -ne "Are We There Yet") {
        Stop-With 2 ("FAIL doctor: window title is '{0}', expected 'Are We There Yet'." -f $title) $evidence "doctor.log"
    }
    $exePath = ""
    try { $exePath = [string]$proc.Path } catch { $exePath = "" }
    if ($exePath -and $active.exe -and ($exePath -ne [string]$active.exe)) {
        Stop-With 2 ("FAIL doctor: pid {0} image is {1}, launched image is {2}." -f $proc.Id, $exePath, $active.exe) $evidence "doctor.log"
    }
    $line = "PASS doctor pid={0} title={1} page={2} exe={3}" -f $proc.Id, $title, $active.page, $active.exe
    Write-Host $line
    Write-Log $evidence "doctor.log" $line
    return @{ Active = $active; Process = $proc; Evidence = $evidence }
}

switch ($Command) {
    "launch" {
        $evidence = New-EvidenceDir $Repo
        Assert-NoForeignApp $Repo
        $existing = Read-Active $Repo
        if ($existing) {
            $live = Get-OurProcess $existing
            if ($live) {
                Stop-With 2 ("FAIL launch: verification pid {0} is already up. drive it, or cleanup before a second launch." -f $live.Id) $evidence "launch.log"
            }
        }
        $exe = Get-BuiltExe $Repo
        if (-not $exe) {
            Stop-With 2 "FAIL launch: TripPlannerApp.exe is not in _work\build. Build the client first (cmake -S . -B _work/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64, then cmake --build _work/build --config Release)." $evidence "launch.log"
        }
        Set-QtBinOnPath $exe
        Clear-ChannelEnv
        $saved = Get-LastDestinationState
        $restoreRecord = [pscustomobject]@{
            hadPrevious             = [bool]$saved.Had
            previousLastDestination = [string]$saved.Value
        }
        $stdout = Join-Path $evidence "app-stdout.log"
        $stderr = Join-Path $evidence "app-stderr.log"
        $exeDir = Split-Path -Parent $exe
        $proc = Start-Process -FilePath $exe -ArgumentList @("--look-lock", "--page", $Page) -WorkingDirectory $exeDir -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
        $ready = $false
        for ($i = 0; $i -lt 60; $i++) {
            Start-Sleep -Milliseconds 500
            $proc.Refresh()
            if ($proc.HasExited) {
                Restore-LastDestination $restoreRecord
                Stop-With 2 ("FAIL launch: the app exited with code {0} before showing a window. See app-stderr.log in the evidence directory." -f $proc.ExitCode) $evidence "launch.log"
            }
            if ($proc.MainWindowHandle -ne [IntPtr]::Zero) { $ready = $true; break }
        }
        if (-not $ready) {
            Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
            Restore-LastDestination $restoreRecord
            Stop-With 2 "FAIL launch: no main window after 30s. The process this run started was stopped." $evidence "launch.log"
        }
        $record = [ordered]@{
            runId                    = (Split-Path -Leaf $evidence)
            pid                      = $proc.Id
            page                     = $Page
            exe                      = $exe
            evidence                 = $evidence
            hadPrevious              = [bool]$saved.Had
            previousLastDestination  = [string]$saved.Value
            args                     = "--look-lock --page $Page"
        }
        Save-Active $record $Repo
        $line = "PASS launch pid={0} page={1} exe={2} evidence={3}" -f $proc.Id, $Page, $exe, $evidence
        Write-Host $line
        Write-Log $evidence "launch.log" $line
        Write-Log $evidence "launch.log" "TP_URL and the artwork, packing, and memories passwords were removed from this process before start. launch.ps1 was not used: it blocks and Import-ArtworkChannelEnv loads the operator User-scope channel."
        exit 0
    }
    "doctor" {
        Invoke-Doctor $Repo | Out-Null
        exit 0
    }
    "drive" {
        $health = Invoke-Doctor $Repo
        $active = $health.Active
        $proc = $health.Process
        $evidence = $health.Evidence
        if ([string]$active.page -ne $Page) {
            $chord = [string]$script:Chord[$Page]
            Set-AppFocus $proc
            [System.Windows.Forms.SendKeys]::SendWait($chord)
            Start-Sleep -Milliseconds 1400
            $proc.Refresh()
            $active.page = $Page
            Save-Active $active $Repo
            Write-Log $evidence "drive.log" ("sent chord {0} for page {1}" -f $chord, $Page)
        }
        try {
            Set-AppFocus $proc
            $bmp = Get-WindowShot $proc
        } catch {
            Stop-With 1 ("FAIL drive: screenshot failed: {0}" -f $_.Exception.Message) $evidence "drive.log"
        }
        $shot = Join-Path $evidence ("shot-{0}.png" -f $Page)
        $bmp.Save($shot, [System.Drawing.Imaging.ImageFormat]::Png)
        $sizeLine = "shot {0} {1}x{2}" -f $shot, $bmp.Width, $bmp.Height
        if ($script:Sample.ContainsKey($Page)) {
            $pt = $script:Sample[$Page]
            try {
                $hex = Get-SampleHex $bmp $pt.X $pt.Y
            } catch {
                $bmp.Dispose()
                Stop-With 1 ("FAIL drive: {0}" -f $_.Exception.Message) $evidence "drive.log"
            }
            $bmp.Dispose()
            if ($hex -ne $script:ProgrammeNavy) {
                Stop-With 1 ("FAIL drive: page {0} sample ({1},{2}) is {3}, expected programme navy {4}. Ctrl+T was not sent. See {5}." -f $Page, $pt.X, $pt.Y, $hex, $script:ProgrammeNavy, $shot) $evidence "drive.log"
            }
            $line = "PASS drive page={0} pixel={1} at ({2},{3}) {4}" -f $Page, $hex, $pt.X, $pt.Y, $sizeLine
        } else {
            $bmp.Dispose()
            $line = "PASS drive page={0} pixel=skipped (capture-look-lock.ps1 has no money sample) {1}" -f $Page, $sizeLine
        }
        Write-Host $line
        Write-Log $evidence "drive.log" $line
        Write-Log $evidence "drive.log" "Side effect: app-stdout.log may contain [UpdateService] Checking for updates at https://pb.rock-my-retirement.com/updates-tripplanner/latest.json. --look-lock does not skip that GET."
        exit 0
    }
    "cleanup" {
        $active = Read-Active $Repo
        $evidence = Read-LastEvidence $Repo
        if ($active) {
            $proc = Get-Process -Id ([int]$active.pid) -ErrorAction SilentlyContinue
            if ($proc -and -not $proc.HasExited) {
                $proc.Refresh()
                if ($proc.ProcessName -eq "TripPlannerApp") {
                    $proc.CloseMainWindow() | Out-Null
                    $deadline = (Get-Date).AddSeconds(2)
                    while (-not $proc.HasExited -and (Get-Date) -lt $deadline) {
                        Start-Sleep -Milliseconds 200
                        $proc.Refresh()
                    }
                    if (-not $proc.HasExited) {
                        Stop-Process -Id $proc.Id -Force
                        $proc.WaitForExit()
                    }
                    Write-Host ("PASS cleanup stopped pid {0}" -f $active.pid)
                } else {
                    Write-Host ("SKIP cleanup kill: pid {0} is {1}" -f $proc.Id, $proc.ProcessName)
                }
            }
            Restore-LastDestination $active
            Remove-Item -LiteralPath (Get-ActivePath $Repo) -Force
        } else {
            Write-Host "PASS cleanup no active instance"
        }
        if (-not $evidence) { $evidence = "(none)" }
        $line = "PASS cleanup evidence kept at $evidence"
        Write-Host $line
        if ($evidence -ne "(none)") { Write-Log $evidence "cleanup.log" $line }
        exit 0
    }
}
