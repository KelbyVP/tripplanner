# Fetch the model files that are too large to commit, under a pinned sha256.
#
# Brief 19 PR 2. yunet, sface, ocec and probe_face.jpg are a few megabytes each
# and live in git; app/tests/tst_models.cpp pins their hashes. The CLIP image
# encoder is 89 MB, so it follows the Phase P rule the ONNX Runtime zip already
# follows: pinned URL, pinned sha256, never in the tree.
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

$failures = @()

function Get-Sha256([string]$path) {
    return (Get-FileHash -Path $path -Algorithm SHA256).Hash.ToLower()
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

    if ([string]::IsNullOrWhiteSpace($row.Sha)) {
        # The unset-pin state the brief allows when a network was never
        # available. Refuse every write rather than fetch something unverified.
        $failures += ("{0} has no pinned sha256, so nothing may be written for it" -f $row.Name)
        continue
    }

    if ((Test-Path $path) -and -not $Force) {
        $got = Get-Sha256 $path
        if ($got -eq $row.Sha) {
            Write-Host ("OK   {0} (already pinned)" -f $row.Name)
            continue
        }
        $failures += ("{0} on disk does not match the pin: want {1}, got {2}. Delete it and re-run." -f $row.Name, $row.Sha, $got)
        continue
    }

    if ($Verify) {
        $failures += ("{0} is absent and -Verify downloads nothing" -f $row.Name)
        continue
    }

    $part = "$path.part"
    if (Test-Path $part) { Remove-Item -Force $part }
    Write-Host ("GET  {0}" -f $row.Name)
    Write-Host ("     {0}" -f $row.Why)
    try {
        Invoke-WebRequest -Uri $row.Url -OutFile $part -UseBasicParsing -TimeoutSec 900
    } catch {
        if (Test-Path $part) { Remove-Item -Force $part -ErrorAction SilentlyContinue }
        $failures += ("{0} download failed: {1}" -f $row.Name, $_.Exception.Message)
        continue
    }

    $got = Get-Sha256 $part
    if ($got -ne $row.Sha) {
        # Refuse on mismatch, and leave nothing behind that a later run could
        # mistake for a good file.
        Remove-Item -Force $part -ErrorAction SilentlyContinue
        $failures += ("{0} sha256 mismatch: want {1}, got {2}. Nothing was written." -f $row.Name, $row.Sha, $got)
        continue
    }
    Move-Item -Force -Path $part -Destination $path
    Write-Host ("OK   {0} ({1} bytes)" -f $row.Name, (Get-Item $path).Length)
    # app/CMakeLists.txt answers "is the model here" at configure time, so a
    # build directory generated before this download still carries
    # TP_HAS_SCREEN_MODEL off and will keep holding every item back with no
    # line of output saying why.
    Write-Host "     Now configure again (cmake -S .) - the model is only looked for at configure time."
}

if ($failures.Count -gt 0) {
    Write-Host "FAIL fetch-models"
    foreach ($f in $failures) { Write-Host ("  " + $f) }
    exit 1
}
Write-Host "PASS fetch-models"
exit 0
