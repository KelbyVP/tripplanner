# ASCII only. Windows PowerShell 5.1.
# Stage 2 signing. publish-release.ps1 and publish-copy.ps1 dot-source this
# file with RunAndroidSign unset. build-android.ps1 sets the flag, then
# dot-sources it. The body runs in the caller scope.
if ($global:RunAndroidSign) {
    # API 37 refuses a package with no certificate.
    $btDir = Split-Path -Parent $aapt2
    $apksigner = Join-Path $btDir "apksigner.bat"
    $zipalign = Join-Path $btDir "zipalign.exe"
    if (-not (Test-Path -LiteralPath $apksigner)) {
        Write-Fail ("missing {0}" -f $apksigner)
    }
    if (-not (Test-Path -LiteralPath $zipalign)) {
        Write-Fail ("missing {0}" -f $zipalign)
    }

    $keystoreDir = Join-Path $env:USERPROFILE ".android"
    $keystore = Join-Path $keystoreDir "debug.keystore"
    if (-not (Test-Path -LiteralPath $keystore)) {
        if (-not (Test-Path -LiteralPath $keystoreDir)) {
            New-Item -ItemType Directory -Path $keystoreDir | Out-Null
        }
        $keytool = Join-Path $JavaHome "bin\keytool.exe"
        if (-not (Test-Path -LiteralPath $keytool)) {
            Write-Fail ("missing {0}" -f $keytool)
        }
        Invoke-Step -Name "keytool" -File $keytool -ArgList @(
            "-genkeypair", "-keystore", $keystore, "-storepass", "android",
            "-alias", "androiddebugkey", "-keypass", "android",
            "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000",
            "-dname", "CN=Android Debug,O=Android,C=US"
        )
    }

    $alignedPkg = Join-Path $BuildDir "app-aligned.apk"
    $signedPkg = Join-Path $BuildDir "app-release-signed.apk"

    # 16 KiB pages (Pixel 10). -P cannot be combined with -p. The alignment
    # argument stays 4 for the rest of the zip entries.
    Invoke-Step -Name "zipalign -f -P 16" -File $zipalign -ArgList @(
        "-f", "-P", "16", "4", $pkg.FullName, $alignedPkg
    )
    Invoke-Step -Name "apksigner sign" -File $apksigner -ArgList @(
        "sign", "--ks", $keystore, "--ks-key-alias", "androiddebugkey",
        "--ks-pass", "pass:android", "--key-pass", "pass:android",
        "--out", $signedPkg, $alignedPkg
    )
    Invoke-Step -Name "apksigner verify" -File $apksigner -ArgList @("verify", $signedPkg)
}
