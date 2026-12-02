# ASCII only. Windows PowerShell 5.1.
# Package byte scan. Does not load a native library as a string.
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
