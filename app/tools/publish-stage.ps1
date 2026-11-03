# ASCII only. Windows PowerShell 5.1.
# Package byte scan and the updates-share copy. Neither may load the whole
# native library as a string, and the share touch runs on a timer so an
# access-denied or hung path cannot pin the publisher.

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
    param(
        [Parameter(Mandatory = $true)][string]$Share,
        [Parameter(Mandatory = $true)][string[]]$Sources,
        # 0 (the default) means no time limit: wait for the copy to finish.
        [int]$TimeoutSec = 0,
        [scriptblock]$Action
    )
    $joined = [string]::Join("|", @($Sources))
    if (-not $Action) {
        $Action = {
            param($Share, $Joined)
            $ErrorActionPreference = "Stop"
            try {
                if (-not (Test-Path -LiteralPath $Share)) { return "absent" }
                foreach ($src in ($Joined -split "\|", -1)) {
                    if (-not $src) { continue }
                    $name = [System.IO.Path]::GetFileName($src)
                    Copy-Item -LiteralPath $src -Destination (Join-Path $Share $name) -Force
                }
                return "copied"
            } catch {
                return "denied"
            }
        }
    }
    $job = Start-Job -ScriptBlock $Action -ArgumentList @($Share, $joined)
    if ($TimeoutSec -gt 0) {
        $done = Wait-Job -Job $job -Timeout $TimeoutSec
    } else {
        $done = Wait-Job -Job $job
    }
    if (-not $done) {
        Stop-Job -Job $job -Force
        Remove-Job -Job $job -Force
        return "timeout"
    }
    $out = @(Receive-Job -Job $job)
    $failed = ($job.State -eq "Failed")
    Remove-Job -Job $job -Force
    if ($failed) { return "denied" }
    if ($out.Count -lt 1) { return "error" }
    return [string]$out[$out.Count - 1]
}

function Test-ScheduledCopyCommand {
    # True only when the task runs THIS checkout's publish-copy.ps1 directly
    # and that file exists. A task pointed at a script in %TEMP%, at another
    # checkout, or at a missing file must not run: register it again with
    # register-publish-copy-task.ps1.
    #
    # The program is checked too, not just the -File token: it must be
    # conhost.exe --headless powershell.exe, or powershell.exe, with no shell
    # operators, so "cmd /c X & powershell -File <real>" is refused. The -File
    # path must be absolute: Test-Path, GetFullPath and Task Scheduler resolve
    # a relative path against three different folders.
    # GetFullPath is lexical; 8.3 names, junctions and \\?\ or UNC spellings
    # are not resolved, so they are refused (fail closed), except a junction
    # inside the real checkout, which is accepted as that checkout.
    param(
        [Parameter(Mandatory = $true)][string]$TaskToRun,
        [Parameter(Mandatory = $true)][string]$RepoRoot
    )
    $cmd = ($TaskToRun -replace '^\s*Task To Run:\s*', '').Trim()
    if ($cmd -match '[&|<>^;`]') { return $false }
    $prog = [regex]::Match($cmd, '^(?:"([^"]+)"|(\S+))\s+(.*)$')
    if (-not $prog.Success) { return $false }
    $exe = $prog.Groups[1].Value
    if (-not $exe) { $exe = $prog.Groups[2].Value }
    $rest = $prog.Groups[3].Value
    $leaf = [System.IO.Path]::GetFileName($exe)
    if ($leaf -ieq "conhost.exe") {
        $inner = [regex]::Match($rest, '(?i)^--headless\s+(?:"[^"]*\\)?powershell\.exe"?\s+(.*)$')
        if (-not $inner.Success) { return $false }
        $rest = $inner.Groups[1].Value
    } elseif ($leaf -ine "powershell.exe") {
        return $false
    }
    $files = [regex]::Matches($rest, '(?i)(?:^|\s)-File\s+(?:"([^"]+\.ps1)"|(\S+\.ps1))')
    if ($files.Count -ne 1) { return $false }
    $path = $files[0].Groups[1].Value
    if (-not $path) { $path = $files[0].Groups[2].Value }
    if ($path -notmatch '^[A-Za-z]:\\') { return $false }
    if (-not (Test-Path -LiteralPath $path)) { return $false }
    $want = [System.IO.Path]::GetFullPath((Join-Path $RepoRoot "app\tools\publish-copy.ps1"))
    $got = [System.IO.Path]::GetFullPath($path)
    return [string]::Equals($want, $got, [System.StringComparison]::OrdinalIgnoreCase)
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
        if ($st -and [string]$st.State -ne "Running" -and $st.LastRunTime -and ([datetime]$st.LastRunTime) -ge $StartedAt.AddSeconds(-1)) {
            if (Test-Path -LiteralPath $ResultFile) { continue }
            return "no-result"
        }
        if ($deadline -and (Get-Date) -ge $deadline) { return "timeout" }
        Start-Sleep -Milliseconds $PollMs
    }
}
