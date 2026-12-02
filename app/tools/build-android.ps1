# ASCII only. Windows PowerShell 5.1.
# Stage 1: configure, build, package, then assert the archive.
# Stage 2: sign, then copy onto a device when a serial is set.
# Pieces: android-toolchain.ps1, android-package.ps1, android-sign.ps1.
param(
    [string]$ClientRoot = "",
    [string]$BuildDir = "",
    [string]$QtAndroid = "C:\Qt\6.11.1\android_arm64_v8a",
    [string]$QtHost = "C:\Qt\6.11.1\msvc2022_64",
    [string]$CMake = "C:\Program Files\CMake\bin\cmake.exe",
    [string]$Ninja = "C:\Qt\Tools\Ninja\ninja.exe",
    [string]$JavaHome = "C:\Program Files\Eclipse Adoptium\jdk-17.0.17.10-hotspot",
    [string]$SdkRoot = "",
    [string]$NdkRoot = ""
)

$ErrorActionPreference = "Stop"
# Detached publish. Do not draw progress, and do not recurse the gradle tree
# for an apk whose path gradle already printed.
$ProgressPreference = "SilentlyContinue"
$global:FailStage = "1"

. (Join-Path $PSScriptRoot "android-toolchain.ps1")
. (Join-Path $PSScriptRoot "android-package.ps1")

$serial = [string]$env:TP_ANDROID_SERIAL
$serial = $serial.Trim()
$global:FailStage = "2"

$global:RunAndroidSign = $true
. (Join-Path $PSScriptRoot "android-sign.ps1")
$global:RunAndroidSign = $false

if (-not $serial) {
    exit 0
}

$global:RunAndroidInstall = $true
. (Join-Path $PSScriptRoot "android-install.ps1")
