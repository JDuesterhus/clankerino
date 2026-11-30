# SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
#
# SPDX-License-Identifier: MIT

<#
.SYNOPSIS
    Deploys the Qt runtime and OpenSSL DLLs next to clankerino.exe so the
    build can be started by double-clicking it.

.DESCRIPTION
    A plain build only contains the executable; Qt and OpenSSL are resolved
    from PATH. This script runs windeployqt into build\bin and copies the
    OpenSSL DLLs that were used for linking (FireDaemon OpenSSL by default).

.PARAMETER QtDir
    The Qt installation that was used to build (default: D:\Qt\6.8.3\msvc2022_64).

.PARAMETER BuildDir
    The CMake build directory (default: <repo>\build).

.PARAMETER OpenSslDir
    The OpenSSL installation that was used to build
    (default: C:\Program Files\FireDaemon OpenSSL 4).

.PARAMETER DebugBuild
    Deploy the debug Qt runtime instead of the release one.

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\deploy-windows.ps1
#>
param(
    [string]$QtDir = "D:\Qt\6.8.3\msvc2022_64",
    [string]$BuildDir = (Join-Path $PSScriptRoot "..\build"),
    [string]$OpenSslDir = "C:\Program Files\FireDaemon OpenSSL 4",
    [switch]$DebugBuild
)

$ErrorActionPreference = "Stop"

$QtDir = [System.IO.Path]::GetFullPath($QtDir)
if (-not [System.IO.Path]::IsPathRooted($BuildDir)) {
    $BuildDir = Join-Path $PSScriptRoot $BuildDir
}
$BuildDir = [System.IO.Path]::GetFullPath($BuildDir)
$OpenSslDir = [System.IO.Path]::GetFullPath($OpenSslDir)

$binDir = Join-Path $BuildDir "bin"
$exe = Join-Path $binDir "clankerino.exe"
$windeployqt = Join-Path $QtDir "bin\windeployqt.exe"

if (-not (Test-Path $exe)) {
    throw "clankerino.exe not found in '$binDir'. Build the 'chatterino' target first."
}
if (-not (Test-Path $windeployqt)) {
    throw "windeployqt not found at '$windeployqt'. Pass -QtDir <your Qt dir>."
}

# windeployqt needs the Qt DLLs on PATH itself
$env:PATH = (Join-Path $QtDir "bin") + ";" + $env:PATH

$deployArgs = @(
    "--no-translations",
    "--no-opengl-sw",
    "--force-openssl"
)
if ($DebugBuild) {
    $deployArgs += "--debug"
} else {
    $deployArgs += "--release"
}
$deployArgs += $exe

Write-Host "Running windeployqt..."
& $windeployqt @deployArgs
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

$sslBin = Join-Path $OpenSslDir "bin"
if (Test-Path $sslBin) {
    $sslDlls = @(Get-ChildItem $sslBin -File |
            Where-Object { $_.Name -match '^lib(crypto|ssl).*\.dll$' })
    if ($sslDlls.Count -eq 0) {
        Write-Warning "No OpenSSL DLLs found in '$sslBin'; Qt may fail to load HTTPS."
    }
    foreach ($dll in $sslDlls) {
        Copy-Item $dll.FullName $binDir -Force
        Write-Host "Copied $($dll.Name)"
    }
} else {
    Write-Warning "OpenSSL directory '$sslBin' not found; HTTPS will not work until the DLLs are copied."
}

Write-Host "Deployed the runtime into '$binDir'. You can now start $exe directly."
