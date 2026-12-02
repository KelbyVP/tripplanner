# File and DPAPI moves for the asset-worker registrar.
# ASCII only. Dot-sourced by register-asset-worker.ps1.
# Requires ops-common.ps1 already loaded in this scope.

function Esc-Single([string]$s) {
  if ($null -eq $s) { return "" }
  return ($s -replace "'", "''")
}

function Protect-FileInPlace([string]$src, [string]$dest) {
  # DPAPI-encrypt $src into $dest (base64), read it back, then delete $src.
  $bytes = [System.IO.File]::ReadAllBytes($src)
  $blob = Protect-TripPlannerBytes $bytes
  [System.IO.File]::WriteAllText($dest, [Convert]::ToBase64String($blob), (New-Object System.Text.UTF8Encoding $false))
  $check = Unprotect-TripPlannerBytes ([Convert]::FromBase64String([System.IO.File]::ReadAllText($dest).Trim()))
  if ([Convert]::ToBase64String($check) -cne [Convert]::ToBase64String($bytes)) {
    throw "encrypted copy of $src does not read back; plaintext left in place"
  }
  Remove-Item -LiteralPath $src -Force
}

function Protect-PlaintextRunners {
  # Move plaintext runners out of the runner folder into a new backup stamp,
  # encrypted, then encrypt any plaintext file already in the backup folder.
  $n = 0
  if (Test-Path -LiteralPath $localDir) {
    $hits = @(Get-ChildItem -LiteralPath $localDir -File -Force | Where-Object {
        $_.Length -lt 1MB -and (Select-String -LiteralPath $_.FullName -Pattern "TP_WORKER_PASSWORD\s*=\s*['""]" -Quiet)
      })
    if ($hits.Count -gt 0) {
      $dest = Join-Path $backupDir (Get-Date -Format "yyyyMMdd-HHmmss")
      New-Item -ItemType Directory -Path $dest -Force | Out-Null
      foreach ($h in $hits) {
        Protect-FileInPlace $h.FullName (Join-Path $dest ($h.Name + ".dpapi"))
        Write-Host ("Moved plaintext runner {0} to {1} (DPAPI-encrypted)" -f $h.Name, $dest)
        $n++
      }
    }
  }
  if (Test-Path -LiteralPath $backupDir) {
    $old = @(Get-ChildItem -LiteralPath $backupDir -File -Recurse -Force | Where-Object { $_.Extension -ine ".dpapi" })
    foreach ($o in $old) {
      Protect-FileInPlace $o.FullName ($o.FullName + ".dpapi")
      Write-Host ("Encrypted backup {0}" -f $o.FullName)
      $n++
    }
  }
  return $n
}