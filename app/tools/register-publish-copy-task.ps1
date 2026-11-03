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
# Run it once, logged on as the user who can write the share, from the
# checkout publish-release.ps1 runs in (D:\Projects\TripPlanner).
# -PrintOnly prints the action as JSON and registers nothing.
param(
    [string]$TaskName = "TripPlannerPublishCopy",
    [string]$RepoRoot = "",
    [switch]$PrintOnly
)

$ErrorActionPreference = "Stop"
if (-not $RepoRoot) {
    $RepoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
}
$RepoRoot = [System.IO.Path]::GetFullPath($RepoRoot).TrimEnd('\')
$copyScript = Join-Path $RepoRoot "app\tools\publish-copy.ps1"
if (-not (Test-Path -LiteralPath $copyScript)) {
    Write-Error "missing $copyScript"
    exit 1
}

$conhost = Join-Path $env:SystemRoot "System32\conhost.exe"
$argLine = '--headless powershell.exe -NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass -File "' + $copyScript + '"'

$action = New-ScheduledTaskAction -Execute $conhost -Argument $argLine -WorkingDirectory $RepoRoot
$settings = New-ScheduledTaskSettingsSet `
    -AllowStartIfOnBatteries `
    -DontStopIfGoingOnBatteries `
    -MultipleInstances IgnoreNew `
    -ExecutionTimeLimit (New-TimeSpan -Minutes 10)
$principal = New-ScheduledTaskPrincipal -UserId $env:USERNAME -LogonType Interactive -RunLevel Limited

if ($PrintOnly) {
    [ordered]@{
        taskName         = $TaskName
        execute          = $action.Execute
        arguments        = $action.Arguments
        workingDirectory = $action.WorkingDirectory
        triggers         = 0
        logonType        = [string]$principal.LogonType
        runLevel         = [string]$principal.RunLevel
    } | ConvertTo-Json -Compress
    exit 0
}

Register-ScheduledTask -TaskName $TaskName -Action $action -Settings $settings `
    -Principal $principal -Force | Out-Null
$task = Get-ScheduledTask -TaskName $TaskName
Write-Host ("Registered {0}: {1} {2}" -f $TaskName, $task.Actions[0].Execute, $task.Actions[0].Arguments)
