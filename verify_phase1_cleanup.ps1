# Phase 1 Verification Script
# Run this to verify all PortAudio/RtAudio references are removed

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "Phase 1 Cleanup Verification" -ForegroundColor Cyan
Write-Host "========================================`n" -ForegroundColor Cyan

# Step 1: Check for old library references in source code
Write-Host "[1/5] Checking source code for PortAudio/RtAudio references..." -ForegroundColor Yellow

$sourceFiles = Get-ChildItem -Path "src" -Include "*.cpp","*.h" -Recurse
$portAudioRefs = $sourceFiles | Select-String -Pattern "portaudio|PortAudio|Pa_" -CaseSensitive:$false
$rtAudioRefs = $sourceFiles | Select-String -Pattern "rtaudio|RtAudio" -CaseSensitive:$false

if ($portAudioRefs -or $rtAudioRefs) {
    Write-Host "  ❌ FOUND old library references in source!" -ForegroundColor Red
    $portAudioRefs | ForEach-Object { Write-Host "     $_" -ForegroundColor Red }
    $rtAudioRefs | ForEach-Object { Write-Host "     $_" -ForegroundColor Red }
} else {
    Write-Host "  ✓ No PortAudio/RtAudio references in source code" -ForegroundColor Green
}

# Step 2: Check CMake files
Write-Host "`n[2/5] Checking CMake files..." -ForegroundColor Yellow

$cmakeFiles = Get-ChildItem -Path "cmake","." -Include "*.cmake","CMakeLists.txt" -Recurse
$cmakeRefs = $cmakeFiles | Select-String -Pattern "portaudio|PortAudio|rtaudio|RtAudio" -CaseSensitive:$false

if ($cmakeRefs) {
    Write-Host "  ⚠ Found references in CMake files (check if they're commented):" -ForegroundColor Yellow
    $cmakeRefs | ForEach-Object { Write-Host "     $_" -ForegroundColor Yellow }
} else {
    Write-Host "  ✓ No PortAudio/RtAudio references in CMake files" -ForegroundColor Green
}

# Step 3: Check if miniaudio.h exists
Write-Host "`n[3/5] Checking for miniaudio.h..." -ForegroundColor Yellow

if (Test-Path "external/miniaudio/miniaudio.h") {
    $fileSize = (Get-Item "external/miniaudio/miniaudio.h").Length / 1KB
    Write-Host "  ✓ miniaudio.h exists ($([math]::Round($fileSize, 0)) KB)" -ForegroundColor Green
} else {
    Write-Host "  ❌ miniaudio.h NOT FOUND!" -ForegroundColor Red
    Write-Host "     Download it manually with:" -ForegroundColor Yellow
    Write-Host "     New-Item -ItemType Directory -Force -Path 'external/miniaudio'" -ForegroundColor Cyan
    Write-Host "     Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h' -OutFile 'external/miniaudio/miniaudio.h'" -ForegroundColor Cyan
}

# Step 4: Check for build artifacts
Write-Host "`n[4/5] Checking for old build artifacts..." -ForegroundColor Yellow

$buildDirs = @("out/build", "build", "cmake-build-debug", "cmake-build-release")
$foundDirs = @()

foreach ($dir in $buildDirs) {
    if (Test-Path $dir) {
        $foundDirs += $dir
    }
}

if ($foundDirs.Count -gt 0) {
    Write-Host "  ⚠ Found build directories (should be cleaned):" -ForegroundColor Yellow
    $foundDirs | ForEach-Object { Write-Host "     $_" -ForegroundColor Yellow }
    Write-Host "     Run: Remove-Item -Recurse -Force out/build/x64-debug" -ForegroundColor Cyan
} else {
    Write-Host "  ✓ No old build artifacts found" -ForegroundColor Green
}

# Step 5: Verify audio source files have miniaudio
Write-Host "`n[5/5] Verifying miniaudio includes..." -ForegroundColor Yellow

$audioFiles = Get-ChildItem -Path "src/audio" -Include "*.cpp" -Recurse
$miniAudioIncludes = $audioFiles | Select-String -Pattern "#include.*miniaudio\.h"

if ($miniAudioIncludes.Count -ge 3) {
    Write-Host "  ✓ Found miniaudio.h includes in audio source files" -ForegroundColor Green
} else {
    Write-Host "  ⚠ miniaudio.h includes may be missing" -ForegroundColor Yellow
    Write-Host "     Expected at least 3 includes, found: $($miniAudioIncludes.Count)" -ForegroundColor Yellow
}

# Summary
Write-Host "`n========================================" -ForegroundColor Cyan
Write-Host "Verification Complete" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan

Write-Host "`nNext Steps:" -ForegroundColor Yellow
Write-Host "1. Download miniaudio.h if missing (see above)" -ForegroundColor White
Write-Host "2. Clean build directory:" -ForegroundColor White
Write-Host "   Remove-Item -Recurse -Force out/build/x64-debug" -ForegroundColor Cyan
Write-Host "3. Reconfigure CMake:" -ForegroundColor White
Write-Host "   cmake -B out/build/x64-debug" -ForegroundColor Cyan
Write-Host "4. Build project:" -ForegroundColor White
Write-Host "   cmake --build out/build/x64-debug" -ForegroundColor Cyan
Write-Host "`n5. If build fails, follow migration_build_fix_plan.md Phase 2-10" -ForegroundColor White

Write-Host "`nPhase 1 cleanup verification complete! 🎉" -ForegroundColor Green
