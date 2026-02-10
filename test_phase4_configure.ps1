# Phase 4 - Step 1: CMake Configuration Test
# This script cleans and reconfigures the build

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "Phase 4: CMake Configuration Test" -ForegroundColor Cyan
Write-Host "========================================`n" -ForegroundColor Cyan

# Step 1: Clean old build directory
Write-Host "[1/3] Cleaning old build directory..." -ForegroundColor Yellow
if (Test-Path "out/build/x64-debug") {
    Remove-Item -Recurse -Force "out/build/x64-debug"
    Write-Host "  Cleaned out/build/x64-debug" -ForegroundColor Green
} else {
    Write-Host "  No old build directory found" -ForegroundColor Gray
}

# Step 2: Configure CMake
Write-Host "`n[2/3] Configuring CMake..." -ForegroundColor Yellow
$configOutput = cmake -B out/build/x64-debug 2>&1

# Check for success messages
$success = $false
$miniAudioFound = $false
$audioEnabled = $false

foreach ($line in $configOutput) {
    Write-Host $line
    
    if ($line -match "miniaudio") {
        $miniAudioFound = $true
    }
    if ($line -match "Audio.*Enabled.*miniaudio") {
        $audioEnabled = $true
    }
}

# Step 3: Verify configuration
Write-Host "`n[3/3] Verifying configuration..." -ForegroundColor Yellow

$errors = @()

if (-not $miniAudioFound) {
    $errors += "miniaudio configuration not found in output"
}

if (-not $audioEnabled) {
    $errors += "Audio subsystem not shown as enabled"
}

if (-not (Test-Path "out/build/x64-debug/CMakeCache.txt")) {
    $errors += "CMakeCache.txt not created"
}

# Check for PortAudio/RtAudio references (should NOT exist)
$portAudioFound = $false
$rtAudioFound = $false

foreach ($line in $configOutput) {
    if ($line -match "PortAudio|portaudio") {
        $portAudioFound = $true
    }
    if ($line -match "RtAudio|rtaudio") {
        $rtAudioFound = $true
    }
}

if ($portAudioFound) {
    $errors += "Found PortAudio reference in CMake output (should be removed)"
}

if ($rtAudioFound) {
    $errors += "Found RtAudio reference in CMake output (should be removed)"
}

# Summary
Write-Host "`n========================================" -ForegroundColor Cyan
if ($errors.Count -eq 0) {
    Write-Host "SUCCESS CMake Configuration Passed!" -ForegroundColor Green
    Write-Host "`nminiaudio detected: " -NoNewline
    Write-Host "YES" -ForegroundColor Green
    Write-Host "Audio enabled: " -NoNewline
    Write-Host "YES" -ForegroundColor Green
    Write-Host "Old libraries: " -NoNewline
    Write-Host "REMOVED" -ForegroundColor Green
    
    Write-Host "`nNext: Run ./test_phase4_build.ps1 to compile" -ForegroundColor Yellow
} else {
    Write-Host "FAILED Configuration has issues:" -ForegroundColor Red
    foreach ($error in $errors) {
        Write-Host "  - $error" -ForegroundColor Red
    }
}
Write-Host "========================================" -ForegroundColor Cyan
