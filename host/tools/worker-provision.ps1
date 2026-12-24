# Worker-account provision for the asset-worker registrar.
# ASCII only. Dot-sourced by register-asset-worker.ps1.
# Requires ops-common.ps1 already loaded in this scope.

function New-WorkerPassword {
  $bytes = New-Object byte[] 32
  $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
  try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
  return ([Convert]::ToBase64String($bytes).TrimEnd("=").Replace("+", "-").Replace("/", "_"))
}

function Read-DpapiText([string]$path) {
  if (-not (Test-Path -LiteralPath $path)) { return $null }
  try {
    return Unprotect-TripPlannerText ([System.IO.File]::ReadAllText($path))
  } catch { return $null }
}

function Format-ProcArgs([string[]]$items) {
  $out = @()
  foreach ($a in $items) {
    if ($a -match '\s') { $out += ('"' + ($a -replace '"', '\"') + '"') }
    else { $out += $a }
  }
  return ($out -join " ")
}

function Get-ProvisionBootstrap {
  # Runs on the PocketBase host. Line 1 is the provision script, base64.
  # Line 2 is the JSON request. Both arrive on stdin; neither is on argv.
  $text = @'
$ErrorActionPreference = "Stop"
$scriptLine = [Console]::In.ReadLine()
$request = [Console]::In.ReadLine()
$dir = Join-Path $env:TEMP ("tp-prov-" + [guid]::NewGuid().ToString("n"))
New-Item -ItemType Directory -Path $dir | Out-Null
$file = Join-Path $dir "provision-asset-worker.ps1"
[System.IO.File]::WriteAllText($file, [System.Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($scriptLine)), (New-Object System.Text.UTF8Encoding $false))
$inner = New-Object System.Diagnostics.ProcessStartInfo
$inner.FileName = "powershell.exe"
$inner.Arguments = "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File `"$file`""
$inner.UseShellExecute = $false
$inner.CreateNoWindow = $true
$inner.RedirectStandardInput = $true
$inner.RedirectStandardOutput = $true
$inner.RedirectStandardError = $true
$child = [System.Diagnostics.Process]::Start($inner)
$child.StandardInput.WriteLine($request)
$child.StandardInput.Close()
$cout = $child.StandardOutput.ReadToEnd()
$cerr = $child.StandardError.ReadToEnd()
$child.WaitForExit()
Remove-Item -LiteralPath $dir -Recurse -Force
if ($cout) { [Console]::Out.Write($cout) }
if ($cerr) { [Console]::Error.Write($cerr) }
exit $child.ExitCode
'@
  return [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($text))
}

function Invoke-WorkerProvision([string]$account, [string]$secret, [string]$pbUrl, [string]$scope = "", [string[]]$scopes = @(), [switch]$autoScopes) {
  $toolsDir = $WorkerToolsDir
  if (-not $toolsDir) { $toolsDir = $PSScriptRoot }
  $provPath = Join-Path $toolsDir "provision-asset-worker.ps1"
  # Raw bytes, not ReadAllText: a default encoding would change the payload
  # the other side hashes against the file.
  $scriptB64 = [Convert]::ToBase64String([System.IO.File]::ReadAllBytes($provPath))
  if (-not $pbUrl) { return @{ ok = $false; detail = "TP_URL required" } }
  $reqMap = [ordered]@{ email = $account; password = $secret; url = $pbUrl }
  if ($scope) { $reqMap["scope"] = $scope }
  if (@($scopes).Count -gt 0) { $reqMap["scopes"] = @($scopes) }
  if ($autoScopes) { $reqMap["auto_scopes"] = $true }
  $request = ($reqMap | ConvertTo-Json -Compress)
  $cmd = @($ProvisionCommand)
  if ($cmd.Count -eq 0) {
    $cmd = @("ssh", "-o", "BatchMode=yes", $ProvisionHost, "powershell", "-NoProfile", "-NonInteractive", "-EncodedCommand", "{BOOTSTRAP}")
    $cmd[$cmd.Count - 1] = Get-ProvisionBootstrap
  }
  $psi = New-Object System.Diagnostics.ProcessStartInfo
  $psi.FileName = $cmd[0]
  $tail = @()
  for ($i = 1; $i -lt $cmd.Count; $i++) { $tail += $cmd[$i] }
  $psi.Arguments = (Format-ProcArgs $tail)
  $psi.CreateNoWindow = $true
  $psi.UseShellExecute = $false
  $psi.RedirectStandardInput = $true
  $psi.RedirectStandardOutput = $true
  $psi.RedirectStandardError = $true
  $p = [System.Diagnostics.Process]::Start($psi)
  # The default StreamWriter follows the console code page. Write the two
  # lines as UTF-8 with no BOM so the other side reads the base64 unchanged.
  $stdin = New-Object System.IO.StreamWriter($p.StandardInput.BaseStream, (New-Object System.Text.UTF8Encoding $false))
  $stdin.WriteLine($scriptB64)
  $stdin.WriteLine($request)
  $stdin.Flush()
  $stdin.Close()
  $out = $p.StandardOutput.ReadToEnd()
  $errText = $p.StandardError.ReadToEnd()
  $p.WaitForExit()
  $detail = (($out + " " + $errText) -replace '\s+', ' ').Trim()
  $action = ""
  if ($detail -match "PROVISIONED created ") { $action = "created" }
  elseif ($detail -match "PROVISIONED reset ") { $action = "reset" }
  return @{ ok = ($p.ExitCode -eq 0 -and $action); action = $action; detail = $detail }
}