# SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
#
# SPDX-License-Identifier: MIT

<#
.SYNOPSIS
    Builds Clankerino on Windows with Visual Studio 2022.

.DESCRIPTION
    Configures the Visual Studio generator if needed, then builds the
    chatterino target. Qt must already be installed. Pass -Deploy to copy
    the Qt and OpenSSL runtime next to the executable.

.PARAMETER QtDir
    Qt installation used to configure a fresh build
    (default: D:\Qt\6.8.3\msvc2022_64 when that directory exists).

.PARAMETER BuildDir
    CMake build directory, relative to the repository root or absolute
    (default: build).

.PARAMETER Config
    RelWithDebInfo or Release.

.PARAMETER Deploy
    Run scripts\deploy-windows.ps1 after a successful build.
#>
param(
    [string]$QtDir = "D:\Qt\6.8.3\msvc2022_64",
    [string]$BuildDir = "build",
    [ValidateSet("Release", "RelWithDebInfo")]
    [string]$Config = "RelWithDebInfo",
    [switch]$Deploy
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not [System.IO.Path]::IsPathRooted($BuildDir)) {
    $BuildDir = Join-Path $root $BuildDir
}

$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) {
        throw "cmake was not found, and vswhere is missing."
    }
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $cmake = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
}
if (-not (Test-Path $cmake)) {
    throw "cmake was not found."
}

$cache = Join-Path $BuildDir "CMakeCache.txt"
if (-not (Test-Path $cache)) {
    if (-not (Test-Path $QtDir)) {
        throw "Qt was not found at $QtDir. Pass -QtDir."
    }
    & $cmake -S $root -B $BuildDir -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$QtDir"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

& $cmake --build $BuildDir --config $Config --target chatterino --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$exe = Join-Path $BuildDir "bin\$Config\clankerino.exe"
if (-not (Test-Path $exe)) {
    $exe = Join-Path $BuildDir "bin\clankerino.exe"
}
Write-Host "Built $exe"

if ($Deploy) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "deploy-windows.ps1") -QtDir $QtDir -BuildDir $BuildDir
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
