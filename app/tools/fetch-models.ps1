# Fetch the model files and the model runtime that are too large to commit,
# under a pinned sha256.
#
# Brief 19 PR 2. yunet, sface, ocec and probe_face.jpg are a few megabytes each
# and live in git; app/tests/tst_models.cpp pins their hashes. The CLIP image
# encoder is 89 MB, so it follows the Phase P rule the ONNX Runtime zip already
# follows: pinned URL, pinned sha256, never in the tree.
#
# Sweep 1 added the second half of that sentence as something this script
# actually does. The ONNX Runtime archive had a recorded sha256 in the root
# CMakeLists and no consumer anywhere, so the desktop build defined no
# TP_HAS_ORT and could not run one byte of the 89 MB it was embedding. The
# archive is a build dependency rather than an asset, so it lands in a machine
# cache and never in the tree.
#
# The pin is the whole point. A model file is opaque - a wrong one produces
# scores rather than an error - so this script refuses on mismatch and leaves
# nothing behind. It never overwrites a good file with a bad one: the download
# lands on a .part, is hashed there, and is renamed only after the hash matches.
#
# A clean clone with no network is a supported state. Nothing here is required
# to build or to test: CMake omits TP_HAS_SCREEN_MODEL, OnnxScreenBackend
# reports ready() == false, ScreeningService holds every item back and
# `Share this day with the trip` stays unavailable. That is the shipped
# behaviour, not a degraded one.
#
#   powershell.exe -NoProfile -ExecutionPolicy Bypass -File app\tools\fetch-models.ps1
#
# -Verify checks what is on disk and downloads nothing.
# -Force re-downloads even when the file on disk already matches.
param(
    [switch]$Verify,
    [switch]$Force
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$ModelsDir = Join-Path $RepoRoot "app\assets\models"
# Where a build dependency goes. app/CMakeLists.txt looks here and nowhere else
# unless TP_ORT_WIN_ROOT names somewhere; both spellings are in one place so the
# script and the build cannot disagree about the path.
$OrtCache = Join-Path $env:LOCALAPPDATA "TripPlanner\ort-cache"

# Downloaded, gitignored. Each row is name / url / sha256. An EMPTY sha256 is a
# refusal, not a skip: an unpinned download is exactly the thing this script
# exists to prevent, so a row with no pin writes nothing and fails the run.
$Fetch = @(
    @{
        Name = "clip_vision_int8.onnx"
        Url  = "https://huggingface.co/Xenova/clip-vit-base-patch32/resolve/main/onnx/vision_model_quantized.onnx"
        Sha  = "583fd1110a514667812fee7d684952aaf82a99b959760c8d7dca7e0ab9839299"
        Why  = "Brief 19 zero-shot screening. OpenAI CLIP ViT-B/32 image encoder, int8. MIT; see LICENSE-clip."
    }
)

# Committed to git. Nothing to download - this half proves the working tree's
# copies are the ones the tests pin, which is the check a clean clone wants.
$Committed = @(
    @{ Name = "yunet.onnx";     Sha = "8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4" }
    @{ Name = "sface.onnx";     Sha = "0ba9fbfa01b5270c96627c4ef784da859931e02f04419c829e83484087c34e79" }
    @{ Name = "ocec.onnx";      Sha = "28fdb1b2782d837a998203d0264f076a00dc501f0bc2318315251a2915dd483c" }
    @{ Name = "probe_face.jpg"; Sha = "2df824812d492f7dc916fa006bd89ae2e2155f03723faeeb12efdf14983ee179" }
)

# Build dependencies. Same pin, same refusal, a different destination: these
# never enter the tree and never enter app/assets/models either, because they
# are not assets. The sha256 is the one recorded in CMakeLists.txt, and
# app/tests/tst_models.cpp fails if the two ever differ - a pin nobody reads is
# how this one sat unused for a fortnight.
$Archives = @(
    @{
        Name    = "onnxruntime-win-x64-1.21.0.zip"
        Url     = "https://github.com/microsoft/onnxruntime/releases/download/v1.21.0/onnxruntime-win-x64-1.21.0.zip"
        Sha     = "5c07bb2805cd666dda75fa9bfa60e75f2f90d478b952298dd9d55c00740d81bf"
        Why     = "ONNX Runtime 1.21.0 for Windows. Screening, face detection and the eye stage all run through it. MIT."
        Into    = "win-x64-1.21.0"
        # What the build actually needs out of the archive. Extracting is not
        # the success condition; these three files existing afterwards is.
        Wants   = @("include\onnxruntime_cxx_api.h", "lib\onnxruntime.lib", "lib\onnxruntime.dll")
    }
)

$failures = @()

function Get-Sha256([string]$path) {
    return (Get-FileHash -Path $path -Algorithm SHA256).Hash.ToLower()
}

# The one download body. Both tables route through it, so the .part rule, the
# unset-pin refusal and the mismatch refusal are written once and cannot drift
# apart between an asset and an archive.
#
# Returns "" when the file at $path is present and matches. Anything else is
# the failure sentence.
function Save-PinnedFile([string]$name, [string]$url, [string]$sha, [string]$path, [string]$why) {
    if ([string]::IsNullOrWhiteSpace($sha)) {
        # The unset-pin state the brief allows when a network was never
        # available. Refuse every write rather than fetch something unverified.
        return ("{0} has no pinned sha256, so nothing may be written for it" -f $name)
    }

    if ((Test-Path $path) -and -not $Force) {
        $got = Get-Sha256 $path
        if ($got -eq $sha) {
            Write-Host ("OK   {0} (already pinned)" -f $name)
            return ""
        }
        return ("{0} on disk does not match the pin: want {1}, got {2}. Delete it and re-run." -f $name, $sha, $got)
    }

    if ($Verify) {
        return ("{0} is absent and -Verify downloads nothing" -f $name)
    }

    $part = "$path.part"
    if (Test-Path $part) { Remove-Item -Force $part }
    Write-Host ("GET  {0}" -f $name)
    Write-Host ("     {0}" -f $why)
    try {
        Invoke-WebRequest -Uri $url -OutFile $part -UseBasicParsing -TimeoutSec 900
    } catch {
        if (Test-Path $part) { Remove-Item -Force $part -ErrorAction SilentlyContinue }
        return ("{0} download failed: {1}" -f $name, $_.Exception.Message)
    }

    $got = Get-Sha256 $part
    if ($got -ne $sha) {
        # Refuse on mismatch, and leave nothing behind that a later run could
        # mistake for a good file.
        Remove-Item -Force $part -ErrorAction SilentlyContinue
        return ("{0} sha256 mismatch: want {1}, got {2}. Nothing was written." -f $name, $sha, $got)
    }
    Move-Item -Force -Path $part -Destination $path
    Write-Host ("OK   {0} ({1} bytes)" -f $name, (Get-Item $path).Length)
    return ""
}

New-Item -ItemType Directory -Force -Path $ModelsDir | Out-Null

foreach ($row in $Committed) {
    $path = Join-Path $ModelsDir $row.Name
    if (-not (Test-Path $path)) {
        $failures += ("{0} is missing from the tree (it is committed, so this is a broken checkout)" -f $row.Name)
        continue
    }
    $got = Get-Sha256 $path
    if ($got -ne $row.Sha) {
        $failures += ("{0} sha256 mismatch: want {1}, got {2}" -f $row.Name, $row.Sha, $got)
        continue
    }
    Write-Host ("OK   {0} (committed)" -f $row.Name)
}

foreach ($row in $Fetch) {
    $path = Join-Path $ModelsDir $row.Name
    $failure = Save-PinnedFile $row.Name $row.Url $row.Sha $path $row.Why
    if ($failure -ne "") { $failures += $failure; continue }
    # app/CMakeLists.txt answers "is the model here" at configure time, so a
    # build directory generated before this download still carries
    # TP_HAS_SCREEN_MODEL off and will keep holding every item back with no
    # line of output saying why.
    Write-Host "     Now configure again (cmake -S .) - the model is only looked for at configure time."
}

foreach ($row in $Archives) {
    $into = Join-Path $OrtCache $row.Into
    $have = $true
    foreach ($want in $row.Wants) {
        if (-not (Test-Path (Join-Path $into $want))) { $have = $false }
    }
    if ($have -and -not $Force) {
        Write-Host ("OK   {0} (already extracted)" -f $row.Name)
        continue
    }
    if ($Verify) {
        $failures += ("{0} is not extracted and -Verify downloads nothing" -f $row.Name)
        continue
    }

    New-Item -ItemType Directory -Force -Path $OrtCache | Out-Null
    $zip = Join-Path $OrtCache $row.Name
    $failure = Save-PinnedFile $row.Name $row.Url $row.Sha $zip $row.Why
    if ($failure -ne "") { $failures += $failure; continue }

    # Extract beside the archive, then move the two directories the build wants
    # into place. The archive's own top-level folder name is not trusted:
    # whatever it is called, include\ and lib\ are what comes out of it.
    $staging = Join-Path $OrtCache ("_extract-" + $row.Into)
    if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }
    try {
        Expand-Archive -Path $zip -DestinationPath $staging -Force
    } catch {
        $failures += ("{0} would not extract: {1}" -f $row.Name, $_.Exception.Message)
        continue
    }
    if (Test-Path $into) { Remove-Item -Recurse -Force $into }
    New-Item -ItemType Directory -Force -Path $into | Out-Null
    foreach ($sub in @("include", "lib")) {
        $found = Get-ChildItem -Path $staging -Recurse -Directory -Filter $sub |
            Select-Object -First 1
        if ($found) { Copy-Item -Recurse -Force $found.FullName (Join-Path $into $sub) }
    }
    Remove-Item -Recurse -Force $staging -ErrorAction SilentlyContinue
    # Extracting is not the success condition. These three files are.
    $missing = @()
    foreach ($want in $row.Wants) {
        if (-not (Test-Path (Join-Path $into $want))) { $missing += $want }
    }
    if ($missing.Count -gt 0) {
        $failures += ("{0} extracted without {1}" -f $row.Name, ($missing -join ", "))
        continue
    }
    # 72 MB, and nothing reads it again once the tree is out of it.
    Remove-Item -Force $zip -ErrorAction SilentlyContinue
    Write-Host ("OK   {0} -> {1}" -f $row.Name, $into)
    Write-Host "     Now configure again (cmake -S .) - the runtime is only looked for at configure time."
}

if ($failures.Count -gt 0) {
    Write-Host "FAIL fetch-models"
    foreach ($f in $failures) { Write-Host ("  " + $f) }
    exit 1
}
Write-Host "PASS fetch-models"
exit 0
