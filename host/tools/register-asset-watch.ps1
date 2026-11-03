# Register the dad2023 event-driven asset watcher as a Windows scheduled task.
# It replaces TripPlannerArtworkWorker and TripPlannerCaptionWorker (one pass
# per minute each) with one windowless task that starts at logon, stays
# running, and runs a pass only when PocketBase realtime reports a row in
# `requested`. Same providers and arguments the minute workers used.
# ASCII only.

param(
  [switch]$Restart
)

$ErrorActionPreference = "Stop"

& (Join-Path $PSScriptRoot "register-asset-worker.ps1") `
  -TaskName "TripPlannerAssetWatch" `
  -WorkerScript "host\tools\asset-watch.mjs" `
  -RunnerName "run-asset-watch.ps1" `
  -WorkerArgs @("--artwork", "--max-images 20 --provider sdxl-comfyui --dry-run", "--caption", "--max-captions 20 --provider ollama-local") `
  -ExtraEnv @("TP_COMFY_URL=http://127.0.0.1:8188") `
  -AtLogon `
  -Restart:$Restart