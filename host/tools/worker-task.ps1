# Scheduled-task shape for the asset-worker registrar.
# ASCII only. Dot-sourced by register-asset-worker.ps1.
# Requires ops-common.ps1 already loaded in this scope.

function To-Span([string]$iso, [string]$what) {
  try { return [System.Xml.XmlConvert]::ToTimeSpan($iso) } catch {
    Write-Host "FAIL $what must be an ISO 8601 duration such as PT0S, got $iso"
    exit 1
  }
}

function New-WorkerTrigger {
  if ($AtLogon) { return New-ScheduledTaskTrigger -AtLogOn -User $env:USERNAME }
  if ($RepetitionDuration) {
    return New-ScheduledTaskTrigger -Once -At (Get-Date) `
      -RepetitionInterval (New-TimeSpan -Minutes 1) `
      -RepetitionDuration (To-Span $RepetitionDuration "-RepetitionDuration")
  }
  # No -RepetitionDuration: repeat indefinitely.
  return New-ScheduledTaskTrigger -Once -At (Get-Date) -RepetitionInterval (New-TimeSpan -Minutes 1)
}

function New-WorkerSettings {
  if ($AtLogon) {
    return New-ScheduledTaskSettingsSet `
      -AllowStartIfOnBatteries `
      -DontStopIfGoingOnBatteries `
      -StartWhenAvailable `
      -MultipleInstances IgnoreNew `
      -RestartCount 999 `
      -RestartInterval (New-TimeSpan -Minutes 1) `
      -ExecutionTimeLimit $limit
  }
  return New-ScheduledTaskSettingsSet `
    -AllowStartIfOnBatteries `
    -DontStopIfGoingOnBatteries `
    -StartWhenAvailable `
    -MultipleInstances IgnoreNew `
    -ExecutionTimeLimit $limit
}

function Get-Shape($trig, $set) {
  $lim = [string]$set.ExecutionTimeLimit
  if (-not $lim -or $lim -eq "P0D") { $lim = "PT0S" }
  $kind = "once"
  if ([string]$trig.CimClass.CimClassName -match "Logon") { $kind = "logon" }
  [ordered]@{
    triggerKind        = $kind
    executionTimeLimit = $lim
    repetitionInterval = [string]$trig.Repetition.Interval
    repetitionDuration = [string]$trig.Repetition.Duration
  }
}

# conhost --headless gives powershell no console window at all, so a task
# that runs while the user is logged on never flashes or holds a window.
function New-WorkerAction([string]$runnerPath) {
  return New-ScheduledTaskAction `
    -Execute (Join-Path $env:SystemRoot "System32\conhost.exe") `
    -Argument "--headless powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$runnerPath`"" `
    -WorkingDirectory $root
}

function Get-RunShape($act, $prin) {
  [ordered]@{
    execute          = [string]$act.Execute
    arguments        = [string]$act.Arguments
    workingDirectory = [string]$act.WorkingDirectory
    userId           = [string]$prin.UserId
    logonType        = [string]$prin.LogonType
    runLevel         = [string]$prin.RunLevel
  }
}