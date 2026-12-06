#requires -Version 5.1
# ASCII only. Windows PowerShell 5.1 reads a BOM-less file as ANSI.
# Structural checks, then the server suite, then the client suite when Qt is installed.
$ErrorActionPreference = "Stop"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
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

& node (Join-Path $Root "tools\local-gate.mjs")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

function Invoke-Gate([string]$Script) {
  $proc = Start-Process -FilePath $Ps -ArgumentList @(
    "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $Script
  ) -WorkingDirectory $Root -Wait -PassThru -NoNewWindow
  if ($null -eq $proc.ExitCode -or $proc.ExitCode -ne 0) {
    $code = $proc.ExitCode
    if ($null -eq $code) { $code = 1 }
    exit $code
  }
}

if ($env:OS -ne "Windows_NT") {
  Write-Host "SKIP tools/verify.ps1: this host is not Windows. The server gate starts pocketbase.exe 0.39.5 under Windows PowerShell 5.1."
  Write-Host "SKIP tools/verify-ui.ps1: this host has no MSVC and Qt kit. The client gate is tools/verify-ui.ps1 on the house PC."
  exit 0
}

Invoke-Gate (Join-Path $Root "tools\verify.ps1")

$qtCandidates = @(
  "D:\SDKs\Qt\6.11.1\msvc2022_64",
  "C:\Qt\6.11.1\msvc2022_64"
)
$qt = $false
foreach ($candidate in $qtCandidates) {
  if (Test-Path -LiteralPath $candidate) { $qt = $true }
}
if (-not $qt) {
  Write-Host "SKIP tools/verify-ui.ps1: no Qt msvc2022_64 kit at D:\SDKs\Qt\6.11.1\msvc2022_64 or C:\Qt\6.11.1\msvc2022_64."
  exit 0
}
Invoke-Gate (Join-Path $Root "tools\verify-ui.ps1")
exit 0
