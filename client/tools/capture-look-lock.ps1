# Re-capture one page's look-lock plates, and record the fixture they paint.
#
# Why this is a script and not a paragraph in README.md: the plates were
# captured by hand, differently each time, and it showed. The six on disk before
# this script existed were shifted one skin each - leaveby-programme.png held
# the Plain skin, leaveby-port.png was a byte-for-byte copy of it, and
# leaveby-deck.png held Programme - because a Ctrl+T was dropped mid-run and
# nobody could tell. They also went on painting "18 min walk + buffer" for weeks
# after the walk pipeline moved the Halifax fixture to 17, because nothing tied
# a PNG to the data inside it.
#
# Two things fix that, and both live here:
#
#   1. Every capture asserts which skin it got. The leave-by page ground is
#      Skin.navy (LeaveByScreen.qml:13), so one pixel names the skin exactly.
#      A dropped Ctrl+T is retried, not silently absorbed.
#   2. On a page that paints the fixture's live day, the same run writes
#      docs/look-lock/<page>-fixture.json, the verbatim record of the day-row
#      strings the capture painted. tst_look_lock_plates
#      compares that record against the live fixture, so a fixture edit fails
#      the client gate until the plates are re-captured. Because the record is
#      only ever written beside a fresh set of PNGs, the gate cannot be greened
#      without actually re-capturing.
#
# This opens a real window on the desktop and drives it with keystrokes. Do not
# type into another window while it runs.
[CmdletBinding()]
param(
    # Which look-lock page to plate. Every page shares the mechanics below; what
    # differs is the launch argument, the plate prefix, and which pixel names the
    # skin. A second copy of this script per page is exactly the shape the header
    # argues against, so the difference is a table, not a file.
    [ValidateSet("today", "leaveby", "ports", "pack", "memories", "screening")]
    [string]$Page = "leaveby",
    [string]$ClientRoot,
    [string]$QtBin = "C:\Qt\6.11.1\msvc2022_64\bin"
)

$ErrorActionPreference = "Stop"
# $PSScriptRoot is not populated inside a param() default block under Windows
# PowerShell 5.1, so the default is resolved here instead.
if (-not $ClientRoot) { $ClientRoot = Split-Path -Parent $PSScriptRoot }
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms

Add-Type @"
using System;
using System.Runtime.InteropServices;
public class TpLookLockWin {
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out RECT r);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hwnd, int n);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

# Without this the window rect comes back in virtual, not physical, pixels on a
# scaled display and every plate is captured at the wrong size.
[void][TpLookLockWin]::SetProcessDPIAware()

$outDir = Join-Path $ClientRoot "docs\look-lock"
$fixturePath = Join-Path $ClientRoot "fixtures\escape_day6.json"
# The repo-root build first, because that is the one tools/verify-ui.ps1 produces
# and therefore the only one guaranteed to hold the screens being plated. That
# order, and the reason for it, live in app-exe-path.ps1 - this script used to
# carry its own copy, and the copy next door went stale without anyone noticing.
. (Join-Path $PSScriptRoot "app-exe-path.ps1")
$exe = Get-TpAppExePath -RepoRoot (Split-Path -Parent $ClientRoot)
if (-not $exe) {
    Write-Host "FAIL capture-look-lock: TripPlannerApp.exe is not built. Build the client first."
    exit 1
}
$exeDir = Split-Path -Parent $exe
if (Test-Path $QtBin) { $env:PATH = $QtBin + ";" + $env:PATH }

# SkinCatalogue::ids() order, which is the order SkinController::cycle() walks,
# paired with each skin's `navy` - the leave-by page ground. Restated here on
# purpose: if a skin's navy changes in SkinCatalogue.cpp this script stops
# reaching that skin and fails loudly, rather than mislabelling a plate.
#
# Every page samples a NAVY pixel, because kraft cannot name a skin - port and
# plain are both #ffffff - and navy is unique across all five. What differs is
# where that navy sits.
#
# Leave-by is a full-bleed navy page and samples its own ground.
#
# The other four pages paint kraft edge to edge. (450,750) used to be navy on
# them, and is not: it reads #e8dcc6 on a build from this tree, on all four. The
# plates that pixel was chosen for came from the stale client\_workuild binary
# this script's own header warns about, so the sample was measuring a page the
# app no longer paints. The navy that IS on those pages is the bottom nav, whose
# inactive icons are drawn in Skin.navy - and Today is never the active tab on
# any of the four, so its icon is navy on every one of them. (64,878) is inside
# it. That is a nav coordinate rather than a page one, which is the point: it
# does not move when a page's layout does.
# Today is the exception to (64,878): that pixel is inside the Today icon, and
# on the Today page the Today icon is the SELECTED one, drawn in penRed. The
# sample moves to the middle bar of the Ports glyph, which is navy on every page
# where Ports is not selected - and Ports is never selected here.
#
# `record` names the day-row keys the page paints and the list it paints beside
# them, or is absent when the page paints no fixture day. That is the difference
# between the pages, so it is a column in this table rather than a branch below.
$pages = @{
    today    = @{ prefix = "today";     x = 186; y = 886
                  record = @{ file = "today-fixture.json"
                              fieldKeys = @("artworkKey", "ashoreRange", "date", "dayKind",
                                       "dayNumber", "portTitle", "postcardNote")
                              listKey = "occasions"; listField = "name" } }
    leaveby  = @{ prefix = "leaveby";   x = 250; y = 750
                  record = @{ file = "leaveby-fixture.json"
                              fieldKeys = @("allAboard", "clockLabel", "groupTitle", "leaveBy",
                                       "locationMeta", "locationTitle", "portTitle",
                                       "positionLabel", "shipTimeLabel", "slackLine",
                                       "travelMeta")
                              listKey = "groupRows"; listField = "line" } }
    ports    = @{ prefix = "ports";     x = 64;  y = 878 }
    pack     = @{ prefix = "pack";      x = 64;  y = 878 }
    memories = @{ prefix = "memories";  x = 64;  y = 878 }
    # Brief 19 PR 6. The proposed-share gallery. An overlay rather than a tab,
    # resting over Memories, so the same nav is beneath it and names the skin.
    screening = @{ prefix = "screening"; x = 64; y = 878 }
}
$pageSpec = $pages[$Page]

$skins = @(
    @{ id = "programme"; navy = "#1f3a5f" },
    @{ id = "port";      navy = "#00408a" },
    @{ id = "deck";      navy = "#0b1b2e" },
    @{ id = "night";     navy = "#05070b" },
    @{ id = "chartroom"; navy = "#061325" }
)

$proc = Start-Process -FilePath $exe `
    -ArgumentList "--look-lock", "--page", $Page -WorkingDirectory $exeDir -PassThru

$hwnd = [IntPtr]::Zero
for ($i = 0; $i -lt 60; $i++) {
    Start-Sleep -Milliseconds 500
    $proc.Refresh()
    if ($proc.HasExited) {
        Write-Host "FAIL capture-look-lock: the app exited with code $($proc.ExitCode) before showing a window"
        exit 1
    }
    if ($proc.MainWindowHandle -ne [IntPtr]::Zero) { $hwnd = $proc.MainWindowHandle; break }
}
if ($hwnd -eq [IntPtr]::Zero) {
    $proc.Kill()
    Write-Host "FAIL capture-look-lock: no main window after 30s"
    exit 1
}
Start-Sleep -Seconds 3

$shell = New-Object -ComObject WScript.Shell

function Stop-App {
    $proc.CloseMainWindow() | Out-Null
    Start-Sleep -Seconds 2
    $proc.Refresh()
    if (-not $proc.HasExited) { $proc.Kill() }
}

function Set-AppFocus {
    [void][TpLookLockWin]::ShowWindow($hwnd, 9)   # SW_RESTORE
    [void][TpLookLockWin]::SetForegroundWindow($hwnd)
    [void]$shell.AppActivate($proc.Id)
    Start-Sleep -Milliseconds 700
}

function Get-WindowShot {
    $rect = New-Object TpLookLockWin+RECT
    [void][TpLookLockWin]::GetWindowRect($hwnd, [ref]$rect)
    $w = $rect.Right - $rect.Left
    $h = $rect.Bottom - $rect.Top
    $bmp = New-Object System.Drawing.Bitmap($w, $h, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $gfx = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $gfx.GetHdc()
    # Flag 2 is PW_RENDERFULLCONTENT: without it a Qt Quick window prints black.
    $ok = [TpLookLockWin]::PrintWindow($hwnd, $hdc, 2)
    $gfx.ReleaseHdc($hdc)
    $gfx.Dispose()
    if (-not $ok) { $bmp.Dispose(); throw "PrintWindow failed" }
    return $bmp
}

function Get-PageGround([System.Drawing.Bitmap]$bmp) {
    # A navy pixel, per the page table: on leave-by the page ground itself, on
    # every other page the bottom nav's inactive Today icon. Navy is the one
    # colour that names a skin uniquely.
    $px = $bmp.GetPixel($pageSpec.x, $pageSpec.y)
    return "#{0:x2}{1:x2}{2:x2}" -f $px.R, $px.G, $px.B
}

function Send-SkinCycle {
    Set-AppFocus
    [System.Windows.Forms.SendKeys]::SendWait("^t")
    Start-Sleep -Milliseconds 1400
}

$written = @()
try {
    foreach ($skin in $skins) {
        $attempt = 0
        while ($true) {
            Set-AppFocus
            $bmp = Get-WindowShot
            $ground = Get-PageGround $bmp
            if ($ground -eq $skin.navy) { break }
            $bmp.Dispose()
            if ($attempt -eq 0 -and $skin.id -eq "programme") {
                throw "look-lock did not start on programme: page ground is $ground"
            }
            $attempt++
            if ($attempt -gt 6) {
                throw "could not reach the $($skin.id) skin: page ground is $ground"
            }
            Send-SkinCycle
        }
        $path = Join-Path $outDir ($pageSpec.prefix + "-" + $skin.id + ".png")
        $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
        Write-Host ("PASS plate {0,-10} ground {1}  {2}x{3}" -f $skin.id, $ground, $bmp.Width, $bmp.Height)
        # The README's "Live captures" table points at jill-leaveby-live.png, and
        # live-now.png has always been a byte copy of it. Both are the Programme
        # capture, so both are written from it rather than re-shot: a second shot
        # of the same window would differ in bytes and mean nothing by it.
        if ($Page -eq "leaveby" -and $skin.id -eq "programme") {
            $bmp.Save((Join-Path $outDir "jill-leaveby-live.png"), [System.Drawing.Imaging.ImageFormat]::Png)
            Copy-Item (Join-Path $outDir "jill-leaveby-live.png") (Join-Path $outDir "live-now.png") -Force
            $written += "jill-leaveby-live.png"
            $written += "live-now.png"
        }
        $bmp.Dispose()
        $written += ($pageSpec.prefix + "-" + $skin.id + ".png")

        if ($skin.id -ne $skins[$skins.Count - 1].id) { Send-SkinCycle }
    }
} finally {
    Stop-App
}

# The fixture record, written only here - beside a set of PNGs that were just
# taken. It is read out of the fixture FILE, not off the window: the only thing
# this script asserts about actual pixels is the skin ground. What the record
# pins is therefore the DATA VERSION the plates were captured beside, which is
# what it is for. That it equals what the plates painted holds because look-lock
# binds these keys from the fixture (LeaveByViewModel::applyLookLock), and THAT
# half is gated separately, by tst_look_lock_plates' binding case.
# A page writes a fixture record when it paints the fixture's live day - today
# and leave-by do; the three tab pages and the gallery paint an empty plate off
# no fixture day, so a record written from them would pin data their plates
# never showed. They stop here, having written their PNGs.
if (-not $pageSpec.record) {
    Write-Host ("PASS capture-look-lock  page {0}  plates {1}" -f $Page, ($written | Sort-Object -Unique).Count)
    exit 0
}

$trip = Get-Content $fixturePath -Raw -Encoding UTF8 | ConvertFrom-Json
$day = $trip.days | Where-Object { $_.date -eq $trip.liveDate } | Select-Object -First 1
if (-not $day) {
    Write-Host "FAIL capture-look-lock: the fixture has no day on its own liveDate"
    exit 1
}

# Every day-row string this page paints, from the table above. Mirrored by
# paintedKeys() in features/leave-by/tests/tst_look_lock_plates.cpp; the test
# fails if the two lists differ.
$spec = $pageSpec.record
$fields = [ordered]@{}
foreach ($key in ($spec.fieldKeys | Sort-Object)) { $fields[$key] = [string]$day.$key }

$listField = $spec.listField
$record = [ordered]@{
    note       = "Written by client/tools/capture-look-lock.ps1 in the same run that took the plates. Do not hand-edit: re-run the capture."
    capturedOn = (Get-Date -Format "yyyy-MM-dd")
    liveDate   = [string]$trip.liveDate
    fields     = $fields
    plates     = @($written | Sort-Object -Unique)
}
$record[$spec.listKey] = @($day.($spec.listKey) | ForEach-Object { [string]$_.$listField })

$recordPath = Join-Path $outDir $spec.file
$tmpPath = $recordPath + ".tmp"
$json = $record | ConvertTo-Json -Depth 6
[System.IO.File]::WriteAllText($tmpPath, $json, (New-Object System.Text.UTF8Encoding($false)))
Move-Item $tmpPath $recordPath -Force
Write-Host ("PASS record {0} {1} field(s) {2} {3} row(s)" -f (Split-Path -Leaf $recordPath),
    $fields.Count, $spec.listKey, $record[$spec.listKey].Count)
Write-Host ("PASS capture-look-lock  plates {0}" -f ($written | Sort-Object -Unique).Count)
