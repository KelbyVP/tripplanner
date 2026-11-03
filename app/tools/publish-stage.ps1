# ASCII only. Windows PowerShell 5.1.
# Package byte scan and the updates-share copy. Neither may load the whole
# native library as a string, and the share copy watches for progress so an
# access-denied or hung path cannot pin the publisher (no total time cap).

function Initialize-NeedleScan {
    if ("TpNeedleScan" -as [type]) { return }
    Add-Type -TypeDefinition @"
using System;
public static class TpNeedleScan {
    public static bool Contains(byte[] hay, int length, byte[] needle) {
        int n = needle.Length;
        if (n == 0 || length < n) return false;
        int[] shift = new int[256];
        for (int i = 0; i < 256; i++) shift[i] = n;
        for (int i = 0; i < n - 1; i++) shift[needle[i] & 0xff] = n - 1 - i;
        int pos = 0;
        int last = n - 1;
        while (pos <= length - n) {
            int j = last;
            while (j >= 0 && hay[pos + j] == needle[j]) j--;
            if (j < 0) return true;
            pos += shift[hay[pos + last] & 0xff];
        }
        return false;
    }
}
"@
}

function Convert-NeedleBytes {
    param(
        [Parameter(Mandatory = $true)][string]$Text,
        [Parameter(Mandatory = $true)][string]$Encoding
    )
    if ($Encoding -eq "ascii") {
        $ascii = [System.Text.Encoding]::ASCII.GetBytes($Text)
        return ,$ascii
    }
    $n = $Text.Length
    $bytes = New-Object byte[] ($n * 2)
    for ($i = 0; $i -lt $n; $i++) {
        $c = [byte][char]$Text[$i]
        if ($Encoding -eq "utf16le") {
            $bytes[$i * 2] = $c
            $bytes[($i * 2) + 1] = 0
        } else {
            $bytes[$i * 2] = 0
            $bytes[($i * 2) + 1] = $c
        }
    }
    return ,$bytes
}

function Find-StreamNeedles {
    param(
        [Parameter(Mandatory = $true)][System.IO.Stream]$Stream,
        [Parameter(Mandatory = $true)][array]$Specs,
        [int]$ChunkSize = 65536
    )
    Initialize-NeedleScan
    if ($ChunkSize -lt 1) { $ChunkSize = 65536 }
    $found = @{}
    $compiled = @()
    $maxLen = 1
    foreach ($spec in $Specs) {
        $name = [string]$spec.Name
        $found[$name] = $false
        $pats = @()
        foreach ($enc in @($spec.Encodings)) {
            $pat = Convert-NeedleBytes -Text $name -Encoding ([string]$enc)
            if ($pat.Length -gt $maxLen) { $maxLen = $pat.Length }
            $pats += ,$pat
        }
        $compiled += @{ Name = $name; Pats = $pats }
    }
    $overlap = $maxLen - 1
    $carry = New-Object byte[] 0
    $buf = New-Object byte[] $ChunkSize
    while ($true) {
        $read = $Stream.Read($buf, 0, $buf.Length)
        if ($read -le 0) { break }
        $windowLen = $carry.Length + $read
        $window = New-Object byte[] $windowLen
        if ($carry.Length -gt 0) {
            [System.Buffer]::BlockCopy($carry, 0, $window, 0, $carry.Length)
        }
        [System.Buffer]::BlockCopy($buf, 0, $window, $carry.Length, $read)
        foreach ($item in $compiled) {
            if ($found[$item.Name]) { continue }
            foreach ($pat in $item.Pats) {
                if ([TpNeedleScan]::Contains($window, $windowLen, $pat)) {
                    $found[$item.Name] = $true
                    break
                }
            }
        }
        $pending = $false
        foreach ($name in @($found.Keys)) {
            if (-not $found[$name]) { $pending = $true; break }
        }
        if (-not $pending) { break }
        if ($windowLen -gt $overlap) {
            $next = New-Object byte[] $overlap
            [System.Buffer]::BlockCopy($window, $windowLen - $overlap, $next, 0, $overlap)
            $carry = $next
        } else {
            $carry = $window
        }
    }
    return $found
}

function Write-Utf8NoBom {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$Text
    )
    $enc = New-Object System.Text.UTF8Encoding $false
    [System.IO.File]::WriteAllText($Path, $Text, $enc)
}

function Copy-ReleaseShare {
    # Copy the staged files onto the share in a background job. There is no
    # time cap: a slow copy that keeps moving runs to the end. A hung call (no
    # progress at all for -StallSec, e.g. Test-Path or a write sitting on a
    # dead SMB session) is reported as "stalled" so the caller's fallback can
    # run. -StallSec 0 turns stall detection off (wait forever).
    # Each file is written as <name>.partial and renamed when complete, so a
    # stopped copy never leaves a half APK or latest.json under its real name.
    # -Action gets ($Share, $Joined, $ProgressFile) and must write something
    # new to $ProgressFile whenever it makes progress.
    param(
        [Parameter(Mandatory = $true)][string]$Share,
        [Parameter(Mandatory = $true)][string[]]$Sources,
        [int]$StallSec = 300,
        [int]$PollMs = 1000,
        [scriptblock]$Action
    )
    $joined = [string]::Join("|", @($Sources))
    if (-not $Action) {
        $Action = {
            param($Share, $Joined, $ProgressFile)
            $ErrorActionPreference = "Stop"
            $total = 0
            $tick = { param($n) [System.IO.File]::WriteAllText($ProgressFile, [string]$n) }
            try {
                & $tick "start"
                if (-not (Test-Path -LiteralPath $Share)) { return "absent" }
                & $tick "share"
                foreach ($src in ($Joined -split "\|", -1)) {
                    if (-not $src) { continue }
                    $name = [System.IO.Path]::GetFileName($src)
                    $final = Join-Path $Share $name
                    $part = $final + ".partial"
                    $in = [System.IO.File]::OpenRead($src)
                    try {
                        $out = [System.IO.File]::Create($part)
                        try {
                            $buf = New-Object byte[] 1048576
                            while (($n = $in.Read($buf, 0, $buf.Length)) -gt 0) {
                                $out.Write($buf, 0, $n)
                                $total += $n
                                & $tick $total
                            }
                        } finally { $out.Dispose() }
                    } finally { $in.Dispose() }
                    Move-Item -LiteralPath $part -Destination $final -Force
                    & $tick ("done " + $name)
                }
                return "copied"
            } catch {
                return "denied"
            }
        }
    }
    $progress = [System.IO.Path]::Combine([System.IO.Path]::GetTempPath(), "tp-sharecopy-" + [guid]::NewGuid().ToString("N") + ".txt")
    $job = Start-Job -ScriptBlock $Action -ArgumentList @($Share, $joined, $progress)
    try {
        $last = $null
        $lastChange = Get-Date
        while ($job.State -eq "Running" -or $job.State -eq "NotStarted") {
            $now = $null
            try {
                if (Test-Path -LiteralPath $progress) { $now = [System.IO.File]::ReadAllText($progress) }
            } catch { $now = $last }
            if ($now -ne $last) { $last = $now; $lastChange = Get-Date }
            if ($StallSec -gt 0 -and ((Get-Date) - $lastChange).TotalSeconds -ge $StallSec) {
                Stop-Job -Job $job
                return "stalled"
            }
            Wait-Job -Job $job -Timeout ([Math]::Max(1, [int][Math]::Ceiling($PollMs / 1000.0))) | Out-Null
        }
        $out = @(Receive-Job -Job $job -ErrorAction SilentlyContinue)
        if ($job.State -eq "Failed") { return "denied" }
        if ($out.Count -lt 1) { return "error" }
        return [string]$out[$out.Count - 1]
    } finally {
        Remove-Job -Job $job -Force -ErrorAction SilentlyContinue
        Remove-Item -LiteralPath $progress -Force -ErrorAction SilentlyContinue
    }
}

function Get-CopyTaskPrograms {
    $sys = Join-Path $env:SystemRoot "System32"
    return @{
        PowerShell = Join-Path $sys "WindowsPowerShell\v1.0\powershell.exe"
        Conhost    = Join-Path $sys "conhost.exe"
    }
}

function Test-ScheduledCopyCommand {
    # True only when the task runs THIS checkout's publish-copy.ps1 directly
    # and that file exists. A task pointed at a script in %TEMP%, at another
    # checkout, or at a missing file must not run: register it again with
    # register-publish-copy-task.ps1.
    #
    # The whole command line is checked, token by token:
    #   <SystemRoot>\System32\WindowsPowerShell\v1.0\powershell.exe, or
    #   <SystemRoot>\System32\conhost.exe --headless <that powershell.exe>,
    #   then only -NoProfile, -NonInteractive, -ExecutionPolicy
    #   Bypass|RemoteSigned|AllSigned, -WindowStyle Hidden (each at most once),
    #   then -File <absolute path>, which must be the last token.
    # Anything else is refused: a bare or relative program name, a program
    # elsewhere, -Command, -EncodedCommand, any other switch, arguments after
    # the -File path, shell operators, %VAR%, and stray quotes.
    # GetFullPath is lexical; 8.3 names, junctions and \\?\ or UNC spellings
    # are not resolved, so they are refused (fail closed), except a junction
    # inside the real checkout, which is accepted as that checkout.
    param(
        [Parameter(Mandatory = $true)][string]$TaskToRun,
        [Parameter(Mandatory = $true)][string]$RepoRoot
    )
    $cmd = ($TaskToRun -replace '^\s*Task To Run:\s*', '').Trim()
    if ($cmd -match '[&|<>^;`%]') { return $false }
    $toks = @()
    foreach ($m in [regex]::Matches($cmd, '"([^"]*)"(?=\s|$)|([^\s"]+)(?=\s|$)|(\S)')) {
        if ($m.Groups[3].Success) { return $false }
        if ($m.Groups[1].Success) { $toks += ,@($m.Groups[1].Value, $true) }
        else { $toks += ,@($m.Groups[2].Value, $false) }
    }
    # Every non-space character must belong to a token.
    $joinedLen = 0
    foreach ($t in $toks) { $joinedLen += $t[0].Length + $(if ($t[1]) { 2 } else { 0 }) }
    if ($joinedLen -ne ($cmd -replace '\s', '').Length) { return $false }
    if ($toks.Count -lt 3) { return $false }
    $progs = Get-CopyTaskPrograms
    $same = { param($a, $b) [string]::Equals($a, $b, [System.StringComparison]::OrdinalIgnoreCase) }
    $i = 0
    if (& $same $toks[0][0] $progs.Conhost) {
        if ($toks.Count -lt 5) { return $false }
        if (-not (& $same $toks[1][0] "--headless")) { return $false }
        if (-not (& $same $toks[2][0] $progs.PowerShell)) { return $false }
        $i = 3
    } elseif (& $same $toks[0][0] $progs.PowerShell) {
        $i = 1
    } else {
        return $false
    }
    $seen = @{}
    while ($i -lt $toks.Count) {
        $t = $toks[$i][0]
        if ($toks[$i][1]) { return $false }
        $key = $t.ToLowerInvariant()
        if ($seen.ContainsKey($key)) { return $false }
        $seen[$key] = $true
        if ($key -eq "-noprofile" -or $key -eq "-noninteractive") { $i++; continue }
        if ($key -eq "-executionpolicy") {
            if ($i + 1 -ge $toks.Count) { return $false }
            if (@("bypass", "remotesigned", "allsigned") -notcontains $toks[$i + 1][0].ToLowerInvariant()) { return $false }
            $i += 2; continue
        }
        if ($key -eq "-windowstyle") {
            if ($i + 1 -ge $toks.Count) { return $false }
            if (-not (& $same $toks[$i + 1][0] "Hidden")) { return $false }
            $i += 2; continue
        }
        if ($key -eq "-file") { break }
        return $false
    }
    if ($i -ge $toks.Count -or $toks[$i][0].ToLowerInvariant() -ne "-file") { return $false }
    if ($i + 2 -ne $toks.Count) { return $false }
    $path = $toks[$i + 1][0]
    if ($path -notmatch '^[A-Za-z]:\\[^"]*\.ps1$') { return $false }
    if (-not (Test-Path -LiteralPath $path)) { return $false }
    $want = [System.IO.Path]::GetFullPath((Join-Path $RepoRoot "app\tools\publish-copy.ps1"))
    $got = [System.IO.Path]::GetFullPath($path)
    return [string]::Equals($want, $got, [System.StringComparison]::OrdinalIgnoreCase)
}

function Invoke-CopyTaskFallback {
    # Run TripPlannerPublishCopy when the direct share copy did not land.
    # Returns "copied", or why it did not: "task-not-ours" (missing, or points
    # elsewhere), "task-run-failed-exit-<n>" (schtasks /Run refused; the wait
    # is skipped instead of looping), or "task-<Wait-CopyTaskResult result>".
    # -Query returns the schtasks /Query /V /FO LIST lines, -Run starts the
    # task and returns its exit code, -GetState is passed to Wait-CopyTaskResult.
    param(
        [Parameter(Mandatory = $true)][string]$RepoRoot,
        [Parameter(Mandatory = $true)][string]$ResultFile,
        [Parameter(Mandatory = $true)][scriptblock]$Query,
        [Parameter(Mandatory = $true)][scriptblock]$Run,
        [Parameter(Mandatory = $true)][scriptblock]$GetState,
        [int]$LimitSec = 0,
        [int]$PollMs = 1000
    )
    $lines = @(& $Query)
    $taskLine = @($lines | Where-Object { [string]$_ -like "Task To Run:*" } | Select-Object -First 1)
    if ($taskLine.Count -ne 1 -or -not (Test-ScheduledCopyCommand -RepoRoot $RepoRoot -TaskToRun ([string]$taskLine[0]))) {
        return "task-not-ours"
    }
    if (Test-Path -LiteralPath $ResultFile) { Remove-Item -LiteralPath $ResultFile -Force }
    $startedAt = Get-Date
    $code = @(& $Run)
    $exit = 1
    if ($code.Count -gt 0) { $exit = [int]$code[$code.Count - 1] }
    if ($exit -ne 0) { return ("task-run-failed-exit-{0}" -f $exit) }
    $r = Wait-CopyTaskResult -ResultFile $ResultFile -StartedAt $startedAt -LimitSec $LimitSec -PollMs $PollMs -GetState $GetState
    if ($r -eq "copied") { return "copied" }
    return ("task-" + $r)
}

function Wait-CopyTaskResult {
    # Wait for TripPlannerPublishCopy to write its result file. No hard time
    # limit by default (-LimitSec 0): a slow but successful copy is reported
    # as copied, not as a failure. The wait ends when the file appears, or
    # when the task has finished a run that started at or after -StartedAt
    # and still wrote no file (a failed run, not a slow one).
    # -GetState returns @{ State = 'Running'|'Ready'|...; LastRunTime = [datetime] }.
    param(
        [Parameter(Mandatory = $true)][string]$ResultFile,
        [Parameter(Mandatory = $true)][datetime]$StartedAt,
        [Parameter(Mandatory = $true)][scriptblock]$GetState,
        [int]$LimitSec = 0,
        [int]$PollMs = 1000
    )
    $deadline = $null
    if ($LimitSec -gt 0) { $deadline = (Get-Date).AddSeconds($LimitSec) }
    while ($true) {
        if (Test-Path -LiteralPath $ResultFile) {
            $body = [System.IO.File]::ReadAllText($ResultFile)
            if ($body.StartsWith("COPY-OK")) { return "copied" }
            return "failed"
        }
        $st = & $GetState
        if (-not $st) {
            # The task is gone (or cannot be read): nothing will write the file.
            if (Test-Path -LiteralPath $ResultFile) { continue }
            return "missing"
        }
        if ($st -and [string]$st.State -ne "Running" -and $st.LastRunTime -and ([datetime]$st.LastRunTime) -ge $StartedAt.AddSeconds(-1)) {
            if (Test-Path -LiteralPath $ResultFile) { continue }
            return "no-result"
        }
        if ($deadline -and (Get-Date) -ge $deadline) { return "timeout" }
        Start-Sleep -Milliseconds $PollMs
    }
}
