# ASCII only. Windows PowerShell 5.1.
# Register TripPlannerPublishCopy: the interactive task publish-release.ps1
# runs when the build session cannot write the updates share.
#
# The task used to run a hand-made script in %TEMP% (tp-copy-0626.ps1) that
# called publish-copy.ps1. Temp got cleaned, the task pointed at a missing
# file, and every publish stopped at "Artifacts staged". This script is the
# only way the task gets made: it runs this checkout's publish-copy.ps1
# directly, hidden (conhost --headless), on demand only (no trigger).
#
# No hard time limit: -ExecutionTimeLimit defaults to PT0S (no limit), so a
# slow share copy is never killed partway (which could leave a partial APK or
# latest.json on the share). Pass an ISO 8601 duration (e.g. PT30M) to set one.
#
# Run it once, logged on as the user who can write the share, from the
# checkout publish-release.ps1 runs in (D:\Projects\TripPlanner).
# -PrintOnly prints the action and settings as JSON and registers nothing.
# After registering, the task is read back from Task Scheduler (action,
# account, logon, run level, time limit, battery settings, enabled, no
# triggers) and the script exits 1 if anything differs from what was asked for.
param(
    [string]$TaskName = "TripPlannerPublishCopy",
    [string]$RepoRoot = "",
    [string]$ExecutionTimeLimit = "PT0S",
    [switch]$PrintOnly
)

$ErrorActionPreference = "Stop"
if (-not $RepoRoot) {
    $RepoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
}
if (-not [System.IO.Path]::IsPathRooted($RepoRoot)) {
    Write-Error "RepoRoot must be an absolute path, got $RepoRoot"
    exit 1
}
$RepoRoot = [System.IO.Path]::GetFullPath($RepoRoot).TrimEnd('\')
$copyScript = Join-Path $RepoRoot "app\tools\publish-copy.ps1"
if (-not (Test-Path -LiteralPath $copyScript)) {
    Write-Error "missing $copyScript"
    exit 1
}
try {
    $limit = [System.Xml.XmlConvert]::ToTimeSpan($ExecutionTimeLimit)
} catch {
    Write-Error "ExecutionTimeLimit must be an ISO 8601 duration such as PT0S, got $ExecutionTimeLimit"
    exit 1
}

$conhost = Join-Path $env:SystemRoot "System32\conhost.exe"
# Full path: publish-release refuses a bare powershell.exe (Test-ScheduledCopyCommand).
$psExe = Join-Path $env:SystemRoot "System32\WindowsPowerShell\v1.0\powershell.exe"
$argLine = '--headless ' + $psExe + ' -NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass -File "' + $copyScript + '"'

$action = New-ScheduledTaskAction -Execute $conhost -Argument $argLine -WorkingDirectory $RepoRoot
$settings = New-ScheduledTaskSettingsSet `
    -AllowStartIfOnBatteries `
    -DontStopIfGoingOnBatteries `
    -MultipleInstances IgnoreNew `
    -ExecutionTimeLimit $limit
$principal = New-ScheduledTaskPrincipal -UserId $env:USERNAME -LogonType Interactive -RunLevel Limited

function Get-TaskShape($a, $s, $p, [int]$triggerCount) {
    $lim = [string]$s.ExecutionTimeLimit
    if (-not $lim -or $lim -eq "P0D") { $lim = "PT0S" }
    [ordered]@{
        execute            = [string]$a.Execute
        arguments          = [string]$a.Arguments
        workingDirectory   = [string]$a.WorkingDirectory
        triggers           = $triggerCount
        logonType          = [string]$p.LogonType
        runLevel           = [string]$p.RunLevel
        executionTimeLimit = $lim
        multipleInstances  = [string]$s.MultipleInstances
        userId             = ([string]$p.UserId -split '\\')[-1]
        disallowStartIfOnBatteries = [string]$s.DisallowStartIfOnBatteries
        stopIfGoingOnBatteries     = [string]$s.StopIfGoingOnBatteries
        enabled            = [string]$s.Enabled
    }
}

$want = Get-TaskShape $action $settings $principal 0

if ($PrintOnly) {
    $out = [ordered]@{ taskName = $TaskName }
    foreach ($k in $want.Keys) { $out[$k] = $want[$k] }
    $out | ConvertTo-Json -Compress
    exit 0
}

Register-ScheduledTask -TaskName $TaskName -Action $action -Settings $settings `
    -Principal $principal -Force | Out-Null

# Read the task back and refuse anything that is not what was asked for.
$task = Get-ScheduledTask -TaskName $TaskName
$got = Get-TaskShape $task.Actions[0] $task.Settings $task.Principal (@($task.Triggers | Where-Object { $_ })).Count
$bad = @()
if (@($task.Actions).Count -ne 1) { $bad += "actions=" + @($task.Actions).Count }
foreach ($k in $want.Keys) {
    if (-not [string]::Equals([string]$want[$k], [string]$got[$k], [System.StringComparison]::OrdinalIgnoreCase)) {
        $bad += ("{0}: want '{1}' got '{2}'" -f $k, $want[$k], $got[$k])
    }
}
if ($bad.Count -gt 0) {
    Write-Error ("Registered {0} does not match: {1}" -f $TaskName, ($bad -join "; "))
    exit 1
}
Write-Host ("Registered {0}: {1} {2} (time limit {3}); read back OK" -f $TaskName, $got.execute, $got.arguments, $got.executionTimeLimit)
