# Register the dad2023 artwork worker as a Windows scheduled task.
# One pass per minute. Credentials from current User/Process env.
# ASCII only.
#
# Live generate uses sdxl-comfyui against local ComfyUI. --dry-run on the
# worker only skips writing client/assets/artwork and the fixture stamp;
# it still leases, renders, and approves. The fake provider is tests only.
#
# The mechanics - env lookup, node discovery, the generated runner, the
# trigger, the settings, the principal - live once in register-asset-worker.ps1.
# Only what differs between the two workers is below.

param(
  [switch]$Restart
)

$ErrorActionPreference = "Stop"

& (Join-Path $PSScriptRoot "register-asset-worker.ps1") `
  -TaskName "TripPlannerArtworkWorker" `
  -WorkerScript "host\tools\artwork-worker.mjs" `
  -RunnerName "run-artwork-worker.ps1" `
  -WorkerArgs @("--max-images", "20", "--provider", "sdxl-comfyui", "--dry-run") `
  -ExtraEnv @("TP_COMFY_URL=http://127.0.0.1:8188") `
  -Restart:$Restart
