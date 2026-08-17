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
# exist in scope_lib / after_write_lib or PocketBase refuses to boot.
$files = @(
  "catalog.js",
  "scope_lib.js",
  "after_write_lib.js",
  "artwork.pb.js",
  "artwork_prompt_lib.js",
  "artwork_style_pack.js",
  "enqueue.pb.js",
  "pipeline/enqueue.js",
  "pipeline/engine.js",
  "pipeline/artwork.js",
  "pipeline/caption.js"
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
Write-Host "OK hooks copied. Restart PocketBase on SERVER-2019."
