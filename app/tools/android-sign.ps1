# ASCII only. Windows PowerShell 5.1.
# Stage 2 signing. publish-release.ps1 and publish-copy.ps1 dot-source this
# file with RunAndroidSign unset. build-android.ps1 sets the flag, then
# dot-sources it. The body runs in the caller scope.
if ($global:RunAndroidSign) {
    # API 33+ requires APK Signature Scheme v2/v3.
    $btDir = Split-Path -Parent $aapt2
    $apksigner = Join-Path $btDir "apksigner.bat"
    $zipalign = Join-Path $btDir "zipalign.exe"
    if (-not (Test-Path -LiteralPath $apksigner)) {
        Write-Fail ("missing {0}" -f $apksigner)
    }
    if (-not (Test-Path -LiteralPath $zipalign)) {
        Write-Fail ("missing {0}" -f $zipalign)
    }

    $ksPath = ""
    $ksAlias = ""
    $ksPass = ""
    $keyPass = ""
    if ($env:TP_RELEASE_KEYSTORE_PATH) {
        $ksPath = $env:TP_RELEASE_KEYSTORE_PATH
        if (-not (Test-Path -LiteralPath $ksPath)) {
            Write-Fail ("missing release keystore at {0}" -f $ksPath)
        }
        if (-not $env:TP_RELEASE_KEYSTORE_PASSWORD -or -not $env:TP_RELEASE_KEY_ALIAS) {
            Write-Fail "TP_RELEASE_KEYSTORE_PATH requires TP_RELEASE_KEYSTORE_PASSWORD and TP_RELEASE_KEY_ALIAS"
        }
        $ksAlias = $env:TP_RELEASE_KEY_ALIAS
        $ksPass = $env:TP_RELEASE_KEYSTORE_PASSWORD
        $keyPass = if ($env:TP_RELEASE_KEY_PASSWORD) { $env:TP_RELEASE_KEY_PASSWORD } else { $ksPass }
    } else {
        Write-Host "WARN  [UNSIGNED/DEBUG] TP_RELEASE_KEYSTORE_PATH unset; signing with local debug.keystore"
        $keystoreDir = Join-Path $env:USERPROFILE ".android"
        $ksPath = Join-Path $keystoreDir "debug.keystore"
        if (-not (Test-Path -LiteralPath $ksPath)) {
            if (-not (Test-Path -LiteralPath $keystoreDir)) {
                New-Item -ItemType Directory -Path $keystoreDir | Out-Null
            }
            $keytool = Join-Path $JavaHome "bin\keytool.exe"
            if (-not (Test-Path -LiteralPath $keytool)) {
                Write-Fail ("missing {0}" -f $keytool)
            }
            Invoke-Step -Name "keytool" -File $keytool -ArgList @(
                "-genkeypair", "-keystore", $ksPath, "-storepass", "android",
                "-alias", "androiddebugkey", "-keypass", "android",
                "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000",
                "-dname", "CN=Android Debug,O=Android,C=US"
            )
        }
        $ksAlias = "androiddebugkey"
        $ksPass = "android"
        $keyPass = "android"
    }

    $alignedPkg = Join-Path $BuildDir "app-aligned.apk"
    $signedPkg = Join-Path $BuildDir "app-release-signed.apk"

    # 16 KiB pages (Pixel 10). -P cannot be combined with -p. The alignment
    # argument stays 4 for the rest of the zip entries.
    Invoke-Step -Name "zipalign -f -P 16" -File $zipalign -ArgList @(
        "-f", "-P", "16", "4", $pkg.FullName, $alignedPkg
    )
    Invoke-Step -Name "apksigner sign" -File $apksigner -ArgList @(
        "sign", "--v2-signing-enabled", "true", "--v3-signing-enabled", "true",
        "--ks", $ksPath, "--ks-key-alias", $ksAlias,
        "--ks-pass", ("pass:" + $ksPass), "--key-pass", ("pass:" + $keyPass),
        "--out", $signedPkg, $alignedPkg
    )
    Invoke-Step -Name "apksigner verify" -File $apksigner -ArgList @("verify", "--v", $signedPkg)
}
