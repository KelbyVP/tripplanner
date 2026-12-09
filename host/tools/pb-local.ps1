#requires -Version 5.1
<#
.SYNOPSIS
  Start and stop a LOCAL TripPlanner PocketBase. ASCII ONLY.

.DESCRIPTION
  The one spin-up in this repo. Dot-source it, then call Start-LocalPocketBase.

  It exists because tools/verify.ps1 held the only code that started a
  PocketBase, upserted a superuser before serve (no installer browser), waited
  on /api/health and handed back a base URL - and the gate deletes its data
  directory on the way out. Running a pipeline by hand needs the same block and
  needs the data to survive, and the obvious move was to copy the block into a
  second script. A copy is the defect this branch has been unwinding, and the
  duplication gate cannot see this one: jscpd reads host/pb_hooks and tools but
  not PowerShell. tests/tools/local_instance.test.js counts the spin-up markers
  across every host/tools/*.ps1 instead.

  ASCII ONLY, for the same reason tools/verify.ps1 is: Windows PowerShell 5.1
  reads a BOM-less file as ANSI, and the gate dot-sources this file, so one
  UTF-8 dash here breaks the gate.

  Loopback only. The listener is bound to 127.0.0.1 by construction, so nothing
  here can reach or be reached by the production instance.

  It writes nothing to any database: it starts a process and returns a handle.
#>

<#
.SYNOPSIS
  Pick a free loopback TCP port.
.DESCRIPTION
  Binds 127.0.0.1:0, reads the port the OS assigned, releases it. The caller
  holds the start lock (Enter-LocalPocketBaseStartLock) from here until its
  PocketBase is healthy, so no other Start-LocalPocketBase picks the same port
  in between.
#>
function Get-FreeLoopbackPort {
  $listener = [System.Net.Sockets.TcpListener]::new([System.Net.IPAddress]::Loopback, 0)
  $listener.Start()
  try {
    return ([System.Net.IPEndPoint]$listener.LocalEndpoint).Port
  } finally {
    $listener.Stop()
  }
}

<#
.SYNOPSIS
  Machine-wide lock held while a local PocketBase is being started.
.DESCRIPTION
  Two gates (a push hook and a publish, or two agents) start their own test
  PocketBase at the same moment. The lock makes the second wait until the first
  is listening, so each sees the other's port as taken.
#>
function Enter-LocalPocketBaseStartLock {
  $mutex = [System.Threading.Mutex]::new($false, "Global\TripPlannerLocalPocketBaseStart")
  try {
    [void]$mutex.WaitOne([TimeSpan]::FromMinutes(5))
  } catch [System.Threading.AbandonedMutexException] {
    # The previous holder died mid-start; the lock is ours now.
  }
  return $mutex
}

function Exit-LocalPocketBaseStartLock {
  param($Mutex)
  if ($null -eq $Mutex) { return }
  try { $Mutex.ReleaseMutex() } catch {}
  $Mutex.Dispose()
}

<#
.SYNOPSIS
  The process listening on a loopback port, or $null when the port is free.
.DESCRIPTION
  Read-only. Start-LocalPocketBase never stops a listener it did not start:
  that listener may be another gate run's test server or a developer's
  run-local instance.
#>
function Get-LoopbackPortOwner {
  param([Parameter(Mandatory = $true)][int]$Port)

  if (-not (Get-Command Get-NetTCPConnection -ErrorAction SilentlyContinue)) { return $null }
  $conn = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue |
    Select-Object -First 1
  if ($null -eq $conn) { return $null }
  $proc = Get-Process -Id $conn.OwningProcess -ErrorAction SilentlyContinue
  $name = if ($proc) { $proc.ProcessName } else { "unknown" }
  return "pid $($conn.OwningProcess) ($name)"
}

<#
.SYNOPSIS
  Read a text file that another process is still writing to.
.DESCRIPTION
  The boot log is a redirected stdout stream the PocketBase process holds open,
  so it must be opened with FileShare.ReadWrite. A missing or unreadable file
  is an empty string, never a throw: the caller is in the middle of deciding
  whether a boot is good, and a log it cannot read is not evidence of anything.
#>
function Read-SharedText {
  param([string]$Path)

  if (-not $Path) { return "" }
  if (-not (Test-Path $Path)) { return "" }
  try {
    $fs = New-Object -TypeName System.IO.FileStream -ArgumentList `
      $Path, ([System.IO.FileMode]::Open), ([System.IO.FileAccess]::Read),
      ([System.IO.FileShare]::ReadWrite)
    try {
      $sr = New-Object -TypeName System.IO.StreamReader -ArgumentList $fs
      try { return $sr.ReadToEnd() } finally { $sr.Dispose() }
    } finally { $fs.Dispose() }
  } catch {
    return ""
  }
}

<#
.SYNOPSIS
  Every "failed to execute <file>" complaint in a PocketBase boot log.
.DESCRIPTION
  A *.pb.js that fails to LOAD does not stop the boot. PocketBase 0.39 prints

    failed to execute bad.pb.js:
     - ReferenceError: cronAddd is not defined at pb.js:1:9(4)

  and then serves anyway, so /api/health answers 200 while every registration
  in that file is silently absent - the reminder cron never fires again and no
  error surfaces anywhere but this log. Measured 2026-08-25 against the real
  0.39.5 exe.

  A static guard cannot close that class: tests/schema/hook_entry_shape.test.js
  bans two token shapes, and a typo'd registration global, goja-rejected
  syntax, a top-level throw or Object.assign(exports, ...) all evade it and all
  raise at boot. The boot itself is the only place that sees them all, and the
  gate already performs one. This function is how the gate reads it.

  The continuation lines (" - ReferenceError: ...") are kept with their header:
  the gate deletes _verify\ on success, so the thrown message is the only thing
  the operator will ever see.
.OUTPUTS
  String[] - one entry per failing hook file. Empty when the boot was clean.
#>
function Get-HookLoadErrors {
  param([string]$LogFile, [string]$ErrFile)

  $hits = @()
  foreach ($path in @($LogFile, $ErrFile)) {
    $text = Read-SharedText -Path $path
    if (-not $text) { continue }
    $lines = $text -split "`r?`n"
    for ($i = 0; $i -lt $lines.Count; $i++) {
      if ($lines[$i] -notmatch 'failed to execute\s+\S+') { continue }
      $msg = $lines[$i].Trim()
      $j = $i + 1
      while ($j -lt $lines.Count -and $lines[$j] -match '^\s*-\s') {
        $msg += " " + $lines[$j].Trim()
        $j++
      }
      $hits += $msg
      $i = $j - 1
    }
  }
  # Comma, deliberately: PowerShell unrolls a returned array, so an empty one
  # would arrive at the caller as $null and @($null).Count is 1, not 0.
  return ,$hits
}

<#
.SYNOPSIS
  Put pocketbase.exe 0.39.5 at $PbExe when the path is empty.
.DESCRIPTION
  host/pocketbase.exe is gitignored. A clean checkout - CI included - has no
  binary, and Start-LocalPocketBase used to throw

    pocketbase.exe missing at $PbExe - download 0.39.5 into pb\

  the moment Test-Path failed. This is the download that throw named. The
  official windows_amd64 zip is pinned by URL and sha256; a mismatch writes
  nothing. A file already at $PbExe is left alone.

  Windows amd64 only: that is the gate runner and the Host CLI machine.
#>
function Ensure-LocalPocketBase {
  param([Parameter(Mandatory = $true)][string]$PbExe)

  if (Test-Path $PbExe) { return }

  $isWinHost = ($env:OS -eq "Windows_NT")
  $arch = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString().ToLower()
  if ($isWinHost) {
    $zipName = "pocketbase_0.39.5_windows_amd64.zip"
    $sha = "2da1b17debb29c969765cf60cbd466b32f4d425d551396354da6bf3997de2a02"
    $binLeaf = "pocketbase.exe"
  } elseif ([System.Runtime.InteropServices.RuntimeInformation]::IsOSPlatform([System.Runtime.InteropServices.OSPlatform]::OSX)) {
    if ($arch -eq "arm64") {
      $zipName = "pocketbase_0.39.5_darwin_arm64.zip"
      $sha = "c28f6a59dc51c1073688f2ec14e386f9e00a62c5c203c37c20376cc0eaff3a10"
    } else {
      $zipName = "pocketbase_0.39.5_darwin_amd64.zip"
      $sha = "a0a3115ec1ca95b92019b9ba6dd801d1a5b00139cb1a9c2766e8084fda08d0b8"
    }
    $binLeaf = "pocketbase"
  } else {
    if ($arch -eq "arm64") {
      $zipName = "pocketbase_0.39.5_linux_arm64.zip"
      $sha = "83b79cae15452673c83269d1676eb41f90cf42854c00b0ea53d33c5e3290d10d"
    } else {
      $zipName = "pocketbase_0.39.5_linux_amd64.zip"
      $sha = "be407d824bcc41468b99051f356fbba9af7f0efd9b46c168482ae25296e799c7"
    }
    $binLeaf = "pocketbase"
  }
  $url = "https://github.com/pocketbase/pocketbase/releases/download/v0.39.5/$zipName"

  $destDir = Split-Path -Parent $PbExe
  if ($destDir -and -not (Test-Path $destDir)) {
    New-Item -ItemType Directory -Path $destDir -Force | Out-Null
  }

  $work = Join-Path ([System.IO.Path]::GetTempPath()) (
    "tp-pb-" + [guid]::NewGuid().ToString("N").Substring(0, 8)
  )
  New-Item -ItemType Directory -Path $work -Force | Out-Null
  $part = Join-Path $work ($zipName + ".part")
  $zip = Join-Path $work $zipName
  $staging = Join-Path $work "extract"

  try {
    # GitHub releases speak TLS 1.2. Set it so a runner whose default is
    # older cannot fail the handshake and look like a missing exe.
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $ProgressPreference = "SilentlyContinue"
    Invoke-WebRequest -Uri $url -OutFile $part -UseBasicParsing -TimeoutSec 300
    $got = (Get-FileHash -Path $part -Algorithm SHA256).Hash.ToLower()
    if ($got -ne $sha) {
      throw "pocketbase.exe sha256 mismatch: want $sha, got $got. Nothing was written."
    }
    Move-Item -Force -Path $part -Destination $zip
    Expand-Archive -Path $zip -DestinationPath $staging -Force
    $found = Get-ChildItem -Path $staging -Filter $binLeaf -Recurse |
      Select-Object -First 1
    if (-not $found) {
      throw "pocketbase.exe missing from the 0.39.5 archive"
    }
    Copy-Item -Force -Path $found.FullName -Destination $PbExe
    if (-not $isWinHost) { & chmod +x $PbExe }
  } catch {
    if ($_.Exception.Message -match "sha256 mismatch|missing from the 0.39.5") {
      throw $_.Exception.Message
    }
    throw ("pocketbase.exe download failed: " + $_.Exception.Message)
  } finally {
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
  }
}

<#
.SYNOPSIS
  Start a local PocketBase and wait until it answers /api/health.
.DESCRIPTION
  Throws on every failure path - port still held, exe missing, process exited
  early, never became healthy - so a caller decides how to report it. The gate
  turns the message into its own FAIL line; the local runner prints it; the
  restore rehearsal catches and turns it into a FAIL plus a scratch delete.

  -HealthAttempts and -SkipSuperuser default to what the gate and the local
  runner already did (60 quarter-second polls, superuser upserted), so neither
  passes either. The rehearsal passes both: a restored production copy is
  larger and slower to open, and nothing may write to it.
.OUTPUTS
  Hashtable: Process, BaseUrl, Port, DataDir, AdminEmail, AdminPassword.
#>
function Start-LocalPocketBase {
  param(
    [Parameter(Mandatory = $true)][string]$PbExe,
    [Parameter(Mandatory = $true)][string]$DataDir,
    [Parameter(Mandatory = $true)][string]$MigDir,
    [Parameter(Mandatory = $true)][string]$HookDir,
    [int]$Port = 0,
    [Parameter(Mandatory = $true)][string]$AdminEmail,
    [Parameter(Mandatory = $true)][string]$AdminPassword,
    [Parameter(Mandatory = $true)][string]$LogFile,
    [Parameter(Mandatory = $true)][string]$ErrFile,
    [int]$HealthAttempts = 60,
    [switch]$SkipSuperuser
  )

  $startLock = Enter-LocalPocketBaseStartLock
  try {
    if ($Port -le 0) {
      $Port = Get-FreeLoopbackPort
    } else {
      $owner = Get-LoopbackPortOwner -Port $Port
      if ($owner) {
        throw "port $Port is already in use by $owner; not stopping it (it may be another gate run or a local instance). Pass -Port 0 to use a free port."
      }
    }

  Ensure-LocalPocketBase -PbExe $PbExe
  if (-not (Test-Path $PbExe)) {
  throw "pocketbase.exe missing at $PbExe - download 0.39.5 into pb\"
  }
  if (-not (Test-Path $MigDir)) { throw "migrations missing at $MigDir" }
  # Superuser BEFORE serve - prevents the installer browser popup.
  # -SkipSuperuser is for a restored production copy: the A.5 rehearsal asserts
  # that copy is intact, and a write of its own would be asserting a database it
  # had just changed. That failure is silent - _superusers is not one of the 33
  # collections in the content manifest, so counts and hashes still match.
  if (-not $SkipSuperuser) {
    & $PbExe superuser upsert $AdminEmail $AdminPassword --dir $DataDir | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "superuser upsert failed (before serve)" }
  }

  $pbArgs = @(
    "serve",
    "--dir", $DataDir,
    "--hooksDir", $HookDir,
    "--migrationsDir", $MigDir,
    "--http", "127.0.0.1:$Port"
  )

  $pbProc = Start-Process -FilePath $PbExe -ArgumentList $pbArgs `
    -RedirectStandardOutput $LogFile -RedirectStandardError $ErrFile -WindowStyle Hidden `
    -PassThru

  $baseUrl = "http://127.0.0.1:$Port"
  $healthy = $false
  for ($i = 0; $i -lt $HealthAttempts; $i++) {
    Start-Sleep -Milliseconds 250
    if ($pbProc.HasExited) {
      $err = ""
      if (Test-Path $ErrFile) { $err = Get-Content $ErrFile -Raw }
      if (Test-Path $LogFile) { $err += "`n" + (Get-Content $LogFile -Raw) }
      throw "pocketbase exited early (code $($pbProc.ExitCode)): $err"
    }
    try {
      $r = Invoke-WebRequest -Uri "$baseUrl/api/health" -UseBasicParsing -TimeoutSec 2
      if ($r.StatusCode -eq 200) { $healthy = $true; break }
    } catch {}
  }
  if (-not $healthy) {
    try { Stop-Process -Id $pbProc.Id -Force; Start-Sleep -Milliseconds 300 } catch {}
    throw "pocketbase did not become healthy on $baseUrl"
  }

  # HEALTHY IS NOT THE SAME AS LOADED. The log above is read only when the
  # process exits early; a hook that raises at load lets the process live, so
  # that path never sees it and this one used to discard the log. Every caller
  # then checked an instance whose hooks were partly missing. Read it here
  # instead - the boot the gate already performs is the only check in the tree
  # that executes a *.pb.js the way PocketBase does.
  $hookErrors = Get-HookLoadErrors -LogFile $LogFile -ErrFile $ErrFile
  if ($hookErrors.Count -gt 0) {
    try { Stop-Process -Id $pbProc.Id -Force; Start-Sleep -Milliseconds 300 } catch {}
    throw ("hook failed to load at boot: " + ($hookErrors -join " | "))
  }

  } finally {
    Exit-LocalPocketBaseStartLock -Mutex $startLock
  }

  return @{
    Process = $pbProc
    BaseUrl = $baseUrl
    Port = $Port
    DataDir = $DataDir
    AdminEmail = $AdminEmail
    AdminPassword = $AdminPassword
  }
}

<#
.SYNOPSIS
  Stop an instance returned by Start-LocalPocketBase. Never deletes data.
.DESCRIPTION
  Deleting the data directory is the CALLER's decision and the two callers
  differ on it: the gate is hermetic and throws its scratch dir away, the local
  runner keeps it so generated rows are still there to review.
#>
function Stop-LocalPocketBase {
  param($Instance)

  if ($null -eq $Instance) { return }
  $proc = $Instance.Process
  if ($null -eq $proc) { return }
  try { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue } catch {}
  Start-Sleep -Milliseconds 300
}
