<#
.SYNOPSIS
    Builds LowTide CE-2B (VST3, Standalone, and C++20 DSP QA Tests) on Windows x64.
.PARAMETER Install
    Copies the built "LowTide CE-2B.vst3" bundle into the VST3 plugins folder.
.PARAMETER JuceDir
    Optional path to an existing local JUCE 8 checkout (skips FetchContent download).
#>
param(
    [switch]$Install,
    [string]$JuceDir = ""
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$env:Path = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")

Push-Location $RepoRoot

try {
    if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
        Write-Error "CMake 3.22+ is required. Install via: winget install Kitware.CMake"
    }

    # juceaide on Windows requires a pure-ASCII build directory path
    $buildDir = if ($RepoRoot -match '[^\x00-\x7F]') {
        Join-Path $env:LOCALAPPDATA "LowTideCE2B-build"
    } else {
        Join-Path $RepoRoot "build\windows-msvc"
    }

    $configureArgs = @("-S", $RepoRoot, "-B", $buildDir, "-G", "Visual Studio 17 2022", "-A", "x64", "-DLOWTIDE_BUILD_TESTS=ON")
    if ($JuceDir -ne "") {
        $configureArgs += "-DJUCE_DIR=$JuceDir"
    }

    Write-Host "==> Configuring LowTide CE-2B (Windows x64 Release) in $buildDir ..." -ForegroundColor Cyan
    & cmake @configureArgs

    Write-Host "==> Building VST3, Standalone, and DSP QA Tests..." -ForegroundColor Cyan
    & cmake --build $buildDir --config Release --parallel

    Write-Host "==> Running DSP QA Test Suite (QA-01..QA-04)..." -ForegroundColor Cyan
    & ctest --test-dir $buildDir -C Release --output-on-failure

    $vst3Path = Join-Path $buildDir "LowTideCE2B_artefacts\Release\VST3\LowTide CE-2B.vst3"
    Write-Host "`nBuild succeeded! VST3 bundle:" -ForegroundColor Green
    Write-Host "  $vst3Path"

    if ($Install) {
        $systemDest = "C:\Program Files\Common Files\VST3"
        $userDest   = Join-Path $env:LOCALAPPDATA "Programs\Common\VST3"
        try {
            if (-not (Test-Path $systemDest)) { New-Item -ItemType Directory -Path $systemDest -Force | Out-Null }
            Copy-Item -Path $vst3Path -Destination $systemDest -Recurse -Force
            Write-Host "Installed to $systemDest\LowTide CE-2B.vst3" -ForegroundColor Green
        } catch {
            if (-not (Test-Path $userDest)) { New-Item -ItemType Directory -Path $userDest -Force | Out-Null }
            Copy-Item -Path $vst3Path -Destination $userDest -Recurse -Force
            Write-Host "Installed to per-user VST3 folder: $userDest\LowTide CE-2B.vst3" -ForegroundColor Green
        }
        Write-Host "Rescan VST3 plugins in REAPER (Preferences -> Plug-ins -> VST -> Re-scan)." -ForegroundColor Cyan
    }
}
finally {
    Pop-Location
}
