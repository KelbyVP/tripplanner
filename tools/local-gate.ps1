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
  $argList = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $Script) + @($GateArgs)
  $proc = Start-Process -FilePath $Ps -ArgumentList $argList -WorkingDirectory $Root -Wait -PassThru -NoNewWindow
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

. (Join-Path $PSScriptRoot "qt-kit.ps1")
$qtPrefix = Resolve-TpQtPrefix
if (-not $qtPrefix) {
  Write-Host ("SKIP tools/verify-ui.ps1: no Qt msvc2022_64 kit at " + ($TpQtKitCandidates -join " or ") + ".")
  exit 0
}
Invoke-Gate (Join-Path $Root "tools\verify-ui.ps1") @("-QtPrefix", $qtPrefix)
exit 0
