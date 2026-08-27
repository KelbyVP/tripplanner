# Register the dad2023 caption worker as a Windows scheduled task.
# One pass per minute. Credentials from current User/Process env.
# ASCII only.
#
# Live generate uses ollama-local. --hold is caption-only (Brief 09 K15); the
# first Escape batch does not pass it, so this task does not either. The fake
# provider is tests only. There is no ComfyUI here, so no TP_COMFY_URL.
#
# The mechanics - env lookup, node discovery, the generated runner, the
# trigger, the settings, the principal - live once in register-asset-worker.ps1.
# Only what differs between the two workers is below.

param(
  [switch]$Restart
)

$ErrorActionPreference = "Stop"

& (Join-Path $PSScriptRoot "register-asset-worker.ps1") `
  -TaskName "TripPlannerCaptionWorker" `
  -WorkerScript "host\tools\caption-worker.mjs" `
  -RunnerName "run-caption-worker.ps1" `
  -WorkerArgs @("--max-captions", "20", "--provider", "ollama-local") `
  -Restart:$Restart
