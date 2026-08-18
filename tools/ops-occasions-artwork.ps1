# Copy occasion-artwork hooks from this repo onto SERVER-2019's pb_hooks.
# ASCII only. Does not restart PocketBase; run register-and-start.ps1 -Restart
# on SERVER-2019 after the copy.
$ErrorActionPreference = "Stop"
$src = "D:\Projects\TripPlanner\pb\pb_hooks"
$dst = "Z:\Dad\Coding\TripPlanner\pb\pb_hooks"
if (-not (Test-Path $dst)) {
  Write-Host "FAIL missing $dst"
  exit 1
}
# Same companions as day/hero artwork: catalog AFTER_WRITE names must
# exist in dispatch_lib / after_write_lib or PocketBase refuses to boot.
$files = @(
  "catalog.js",
  "dispatch_lib.js",
  "after_write_lib.js",
  "artwork.pb.js",
  "artwork_prompt_lib.js",
  "artwork_style_pack.js",
  "enqueue.pb.js",
  "pipeline/enqueue.js",
  "pipeline/engine.js",
  "pipeline/artwork.js",
  "pipeline/caption.js",
  "pipeline/lifecycle.js"
)
foreach ($n in $files) {
  $from = Join-Path $src $n
  $to = Join-Path $dst $n
  if (-not (Test-Path $from)) { throw "missing $from" }
  $parent = Split-Path -Parent $to
  if (-not (Test-Path $parent)) { New-Item -ItemType Directory -Path $parent | Out-Null }
  Copy-Item -Path $from -Destination $to -Force
  Write-Host ("copied " + $n)
}
# A prior copy left per-subject wrappers on SERVER-2019. Those still
# register after this deploy, so a day write double-enqueues.
$retired = @(
  "days_artwork.pb.js",
  "days_artwork_lib.js",
  "occasions_artwork.pb.js",
  "occasions_artwork_lib.js",
  "days_caption.pb.js",
  "days_caption_lib.js",
  "occasions_caption.pb.js"
)
foreach ($n in $retired) {
  $gone = Join-Path $dst $n
  if (Test-Path $gone) {
    Remove-Item -Path $gone -Force
    Write-Host ("removed " + $n)
  }
}
$still = @()
foreach ($n in $retired) {
  if ($n -notlike "*.pb.js") { continue }
  if (Test-Path (Join-Path $dst $n)) { $still += $n }
}
if ($still.Count -gt 0) {
  Write-Host ("FAIL retired hook still present: " + ($still -join ", "))
  exit 1
}
Write-Host "OK hooks copied. Restart PocketBase on SERVER-2019."
