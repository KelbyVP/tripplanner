#requires -Version 5.1
# ASCII only. Windows PowerShell 5.1 reads a BOM-less file as ANSI.
# Structural checks, then the server suite, then the client suite when Qt is installed.
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$env:VSCMD_SKIP_SENDTELEMETRY = "1"

# Git runs .githooks/pre-push under MSYS2 sh.exe, which prepends Git\mingw64\bin
# and Git\usr\bin to PATH and hands Cygwin pseudo-pipe handles to child processes.
# Strip MSYS2 DLL directories and env vars so CMake and OpenCppCoverage run in the
# same native Win32 environment as direct PowerShell invocations.
if ($env:OS -eq "Windows_NT" -and $env:PATH) {
  $cleanParts = @()
  foreach ($part in ($env:PATH -split ';')) {
    if (-not $part) { continue }
    if ($part -match '(?i)[\\/]Git[\\/](usr|mingw64)[\\/]bin([\\/])?$') { continue }
    $cleanParts += $part
  }
  $gitCmd = Join-Path ${env:ProgramFiles} "Git\cmd"
  if ((Test-Path -LiteralPath $gitCmd) -and -not ($cleanParts -contains $gitCmd)) {
    $cleanParts += $gitCmd
  }
  $env:PATH = ($cleanParts -join ';')
  foreach ($msysVar in @("MSYSTEM", "MSYS", "SHLVL", "ORIGINAL_PATH", "EXECIGNORE")) {
    Remove-Item ("Env:" + $msysVar) -ErrorAction SilentlyContinue
  }
}

$Ps = Join-Path $env:SystemRoot "System32\WindowsPowerShell\v1.0\powershell.exe"
if (-not (Test-Path -LiteralPath $Ps)) {
  Write-Host "FAIL  System32 PowerShell missing at $Ps"
  exit 1
}
$node = Get-Command node -ErrorAction SilentlyContinue
if (-not $node) {
  Write-Host "FAIL  node is not on PATH"
  exit 1
}
$pwshCmd = Get-Command pwsh -ErrorAction SilentlyContinue
if (-not $pwshCmd) {
  Write-Host "FAIL  pwsh (PowerShell 7) is not on PATH for keel-check.ps1"
  exit 1
}

& $pwshCmd.Source -NoProfile -File ([IO.Path]::Combine($Root, "tools", "keel-check.ps1"))
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& node ([IO.Path]::Combine($Root, "tools", "local-gate.mjs"))
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

function Invoke-Gate([string]$Script, [string[]]$GateArgs = @()) {
  $quotedArgs = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ('"' + $Script + '"'))
  foreach ($ga in @($GateArgs)) {
    if ($ga -match '\s') { $quotedArgs += ('"' + $ga + '"') }
    else { $quotedArgs += $ga }
  }
  $gateId = [guid]::NewGuid().ToString("N").Substring(0, 8)
  $gateOut = Join-Path $env:TEMP ("tp-local-gate-out-" + $gateId + ".log")
  $gateErr = Join-Path $env:TEMP ("tp-local-gate-err-" + $gateId + ".log")
  try {
    $cmdBody = ('""' + $Ps + '" ' + ($quotedArgs -join ' ') + ' > "' + $gateOut + '" 2> "' + $gateErr + '""')
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = (Join-Path $env:SystemRoot "System32\cmd.exe")
    $psi.Arguments = ("/d /s /c " + $cmdBody)
    $psi.WorkingDirectory = $Root
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $proc = [System.Diagnostics.Process]::Start($psi)
    while (-not $proc.HasExited) {
      Start-Sleep -Milliseconds 250
    }
    $proc.WaitForExit()
    $exitCode = [int]$proc.ExitCode
    if (Test-Path -LiteralPath $gateOut) {
      $outTail = Get-Content -LiteralPath $gateOut -Tail 30 -ErrorAction SilentlyContinue
      if ($outTail) { Write-Host ($outTail -join [Environment]::NewLine) }
    }
    if (Test-Path -LiteralPath $gateErr) {
      $errTail = Get-Content -LiteralPath $gateErr -Tail 30 -ErrorAction SilentlyContinue
      if ($errTail) { Write-Host ($errTail -join [Environment]::NewLine) }
    }
    if ($exitCode -ne 0) {
      exit $exitCode
    }
  } finally {
    Remove-Item -LiteralPath $gateOut, $gateErr -Force -ErrorAction SilentlyContinue
  }
}

if ($env:OS -ne "Windows_NT") {
  Write-Host "SKIP tools/verify.ps1: this host is not Windows. The server gate starts pocketbase.exe 0.39.5 under Windows PowerShell 5.1."
  Write-Host "SKIP tools/verify-ui.ps1: this host has no MSVC and Qt kit. The client gate is tools/verify-ui.ps1 on the house PC."
  exit 0
}

Invoke-Gate (Join-Path $Root "tools\verify.ps1")

. (Join-Path $PSScriptRoot "qt-kit.ps1")
$qtPrefix = Resolve-TpQtPrefix
if (-not $qtPrefix) {
  Write-Host ("SKIP tools/verify-ui.ps1: no Qt msvc2022_64 kit at " + ($TpQtKitCandidates -join " or ") + ".")
  exit 0
}
Invoke-Gate (Join-Path $Root "tools\verify-ui.ps1") @("-QtPrefix", $qtPrefix)
exit 0
