# ========================================
# Jester Voice Control System
# x64 Build Script for Windows
# ========================================

Write-Host ""
Write-Host "╔════════════════════════════════════════════╗"
Write-Host "║  Jester Voice Control System - Build      ║"
Write-Host "║  Target: x64 (DCS World Compatible)        ║"
Write-Host "╚════════════════════════════════════════════╝"
Write-Host ""

# Configuration
$vsPath = "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvarsall.bat"
$buildDir = "out/build/x64-debug"
$sourceDir = Get-Location

# Check if Visual Studio environment exists
if (-not (Test-Path $vsPath)) {
    Write-Host "ERROR: Visual Studio x64 tools not found at:" -ForegroundColor Red
    Write-Host "  $vsPath" -ForegroundColor Red
    Write-Host ""
    Write-Host "Please install Visual Studio with C++ development tools" -ForegroundColor Yellow
    exit 1
}

# Parse command line arguments
param(
    [switch]$Clean,
    [switch]$Configure,
    [switch]$Build,
    [switch]$All,
    [switch]$Help
)

if ($Help) {
    Write-Host "Usage: .\build-x64.ps1 [options]"
    Write-Host ""
    Write-Host "Options:"
    Write-Host "  -Clean      Clean build directory"
    Write-Host "  -Configure  Run CMake configuration"
    Write-Host "  -Build      Build the project"
    Write-Host "  -All        Clean + Configure + Build (default)"
    Write-Host "  -Help       Show this help message"
    Write-Host ""
    exit 0
}

# Default to -All if no options specified
if (-not ($Clean -or $Configure -or $Build)) {
    $All = $true
}

# Clean
if ($Clean -or $All) {
    Write-Host "[1/3] Cleaning build directory..." -ForegroundColor Cyan
    if (Test-Path $buildDir) {
        Remove-Item -Recurse -Force $buildDir
        Write-Host "  ✓ Build directory cleaned" -ForegroundColor Green
    } else {
        Write-Host "  ✓ Build directory already clean" -ForegroundColor Green
    }
    Write-Host ""
}

# Configure
if ($Configure -or $All) {
    Write-Host "[2/3] Configuring with CMake (x64)..." -ForegroundColor Cyan
    
    $cmakeCmd = @"
"$vsPath" x64 && cmake -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=Debug -DJESTER_BUILD_AUDIO=ON -DJESTER_BUILD_TTS=ON -DJESTER_DOWNLOAD_MODELS=ON
"@
    
    $result = cmd /c $cmakeCmd 2>&1
    
    if ($LASTEXITCODE -eq 0) {
        Write-Host "  ✓ Configuration successful" -ForegroundColor Green
        # Show platform info
        $result | Select-String -Pattern "Platform Configuration|Architecture|Target|x64" | ForEach-Object {
            Write-Host "  $_" -ForegroundColor Gray
        }
    } else {
        Write-Host "  ✗ Configuration failed" -ForegroundColor Red
        Write-Host $result
        exit 1
    }
    Write-Host ""
}

# Build
if ($Build -or $All) {
    Write-Host "[3/3] Building project..." -ForegroundColor Cyan
    
    $buildCmd = @"
"$vsPath" x64 && cmake --build $buildDir
"@
    
    $buildStart = Get-Date
    $result = cmd /c $buildCmd 2>&1
    $buildEnd = Get-Date
    $buildTime = ($buildEnd - $buildStart).TotalSeconds
    
    if ($LASTEXITCODE -eq 0) {
        Write-Host "  ✓ Build successful" -ForegroundColor Green
        Write-Host "  ⏱  Build time: $([math]::Round($buildTime, 1))s" -ForegroundColor Gray
        
        # Show built executables
        Write-Host ""
        Write-Host "Built executables (x64):" -ForegroundColor Cyan
        Get-ChildItem "$buildDir/bin/*.exe" | ForEach-Object {
            $sizeMB = [math]::Round($_.Length / 1MB, 2)
            Write-Host "  ✓ $($_.Name) ($sizeMB MB)" -ForegroundColor Green
        }
        
        # Check for ONNX Runtime DLL
        if (Test-Path "$buildDir/bin/onnxruntime.dll") {
            Write-Host "  ✓ onnxruntime.dll (copied)" -ForegroundColor Green
        }
    } else {
        Write-Host "  ✗ Build failed" -ForegroundColor Red
        
        # Show errors
        $errors = $result | Select-String -Pattern "error" -Context 0,2
        if ($errors) {
            Write-Host ""
            Write-Host "Build errors:" -ForegroundColor Red
            $errors | Select-Object -First 10 | ForEach-Object {
                Write-Host "  $_" -ForegroundColor Red
            }
        }
        exit 1
    }
    Write-Host ""
}

# Summary
Write-Host "════════════════════════════════════════════" -ForegroundColor Cyan
Write-Host ""
Write-Host "Build complete! Next steps:" -ForegroundColor Green
Write-Host "  • Run tests:      cd $buildDir/bin; .\test_miniaudio.exe" -ForegroundColor Yellow
Write-Host "  • Run TTS demo:   cd $buildDir/bin; .\tts_demo.exe" -ForegroundColor Yellow
Write-Host "  • Run main app:   cd $buildDir/bin; .\JesterVoiceControlSystem.exe" -ForegroundColor Yellow
Write-Host ""
