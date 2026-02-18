# ========================================
# Jester Voice Control System
# Quick Build Script
# ========================================
# This script handles everything: configure + build
# Always uses Visual Studio generator (most reliable)

param(
    [ValidateSet("Debug", "Release", "RelWithDebInfo", "MinSizeRel")]
    [string]$Config = "Release",
    [string]$Target = "",
    [switch]$Rebuild
)

$ErrorActionPreference = "Stop"

Write-Host ""
Write-Host "╔════════════════════════════════════════════╗" -ForegroundColor Cyan
Write-Host "║   Jester Voice Control System - Quick Build ║" -ForegroundColor Cyan
Write-Host "╚════════════════════════════════════════════╝" -ForegroundColor Cyan
Write-Host ""

$BuildDir = "build"

# Rebuild = clean everything
if ($Rebuild -and (Test-Path $BuildDir)) {
    Write-Host "Cleaning build directory..." -ForegroundColor Yellow
    Remove-Item $BuildDir -Recurse -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 500
}

# Check if configuration exists
$NeedsConfig = $false
if (-not (Test-Path $BuildDir)) {
    $NeedsConfig = $true
} elseif (-not (Test-Path "$BuildDir\CMakeCache.txt")) {
    $NeedsConfig = $true
}

if ($NeedsConfig) {
    Write-Host "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━" -ForegroundColor Cyan
    Write-Host "  STEP 1: Configuration" -ForegroundColor Cyan
    Write-Host "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━" -ForegroundColor Cyan
    Write-Host ""
    
    .\configure.ps1 -BuildType $Config
    
    if ($LASTEXITCODE -ne 0) {
        Write-Host ""
        Write-Host "Configuration failed. Cannot proceed." -ForegroundColor Red
        exit 1
    }
}

Write-Host ""
Write-Host "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━" -ForegroundColor Cyan
Write-Host "  STEP 2: Build" -ForegroundColor Cyan
Write-Host "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━" -ForegroundColor Cyan
Write-Host ""

.\build.ps1 -Config $Config -Target $Target

if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "Build failed." -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "╔════════════════════════════════════════════╗" -ForegroundColor Green
Write-Host "║            BUILD COMPLETE                  ║" -ForegroundColor Green
Write-Host "╚════════════════════════════════════════════╝" -ForegroundColor Green
Write-Host ""

# Show what was built
if (Test-Path "$BuildDir\bin\$Config\JesterVoiceControlSystem.exe") {
    Write-Host "Main Application:" -ForegroundColor Cyan
    Write-Host "  $BuildDir\bin\$Config\JesterVoiceControlSystem.exe" -ForegroundColor White
    Write-Host ""
    Write-Host "To run:" -ForegroundColor Cyan
    Write-Host "  cd $BuildDir\bin\$Config" -ForegroundColor Gray
    Write-Host "  .\JesterVoiceControlSystem.exe" -ForegroundColor Gray
    Write-Host ""
}

# Show available test executables
$TestExes = Get-ChildItem "$BuildDir\bin\$Config\test_*.exe" -ErrorAction SilentlyContinue
if ($TestExes) {
    Write-Host "Test Executables:" -ForegroundColor Cyan
    foreach ($test in $TestExes) {
        Write-Host "  $($test.Name)" -ForegroundColor White
    }
    Write-Host ""
}
