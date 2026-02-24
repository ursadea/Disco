# Rebuild Disco with console output enabled
# Run this in x64 Native Tools Command Prompt OR it will find VS and configure x64 automatically

$ErrorActionPreference = "Stop"

Write-Host "=== Disco Rebuild with Console Output ===" -ForegroundColor Cyan
Write-Host ""

# Find Visual Studio
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (!(Test-Path $vswhere)) {
    Write-Host "ERROR: Could not find vswhere.exe" -ForegroundColor Red
    exit 1
}

$vsPath = & $vswhere -version "[18.0,19.0)" -prerelease -property installationPath
if (!$vsPath) {
    Write-Host "ERROR: Visual Studio 2026 not found" -ForegroundColor Red
    exit 1
}

Write-Host "Found VS 2026 at: $vsPath" -ForegroundColor Green

# Set up x64 environment
$vcvars = "$vsPath\VC\Auxiliary\Build\vcvars64.bat"
if (!(Test-Path $vcvars)) {
    Write-Host "ERROR: vcvars64.bat not found" -ForegroundColor Red
    exit 1
}

Write-Host "Setting up x64 environment..." -ForegroundColor Yellow

# Use cmd to run vcvars and then cmake
& cmd /c "`"$vcvars`" >nul && cmake --preset x64-release"
if ($LASTEXITCODE -ne 0) {
    Write-Host "ERROR: Configuration failed" -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "Building..." -ForegroundColor Yellow

& cmd /c "`"$vcvars`" >nul && cmake --build out/build/x64-release"
if ($LASTEXITCODE -ne 0) {
    Write-Host "ERROR: Build failed" -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "=== Build Successful ===" -ForegroundColor Green
Write-Host "Executable: out\build\x64-release\bin\DiscoFlightAssistant.exe"
Write-Host ""
Write-Host "Running with console output..." -ForegroundColor Cyan
Write-Host ""

& ".\out\build\x64-release\bin\DiscoFlightAssistant.exe"
