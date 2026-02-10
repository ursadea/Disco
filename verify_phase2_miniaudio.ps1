# Phase 2 Verification Script
# Verify miniaudio is properly set up

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "Phase 2: miniaudio Setup Verification" -ForegroundColor Cyan
Write-Host "========================================`n" -ForegroundColor Cyan

$allPassed = $true

# Check 1: miniaudio.h exists
Write-Host "[1/5] Checking miniaudio.h exists..." -ForegroundColor Yellow
if (Test-Path "external/miniaudio/miniaudio.h") {
    $fileSize = (Get-Item "external/miniaudio/miniaudio.h").Length
    $sizeMB = [math]::Round($fileSize / 1MB, 2)
    Write-Host "  ✓ miniaudio.h exists ($sizeMB MB)" -ForegroundColor Green
    
    if ($fileSize -lt 1000000) {
        Write-Host "  ⚠ WARNING: File seems too small (should be ~4MB)" -ForegroundColor Yellow
        $allPassed = $false
    }
} else {
    Write-Host "  ❌ miniaudio.h NOT FOUND!" -ForegroundColor Red
    Write-Host "     Run: Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h' -OutFile 'external/miniaudio/miniaudio.h'" -ForegroundColor Cyan
    $allPassed = $false
}

# Check 2: CMakeLists.txt has MINIAUDIO_FOUND
Write-Host "`n[2/5] Checking CMakeLists.txt configuration..." -ForegroundColor Yellow
$cmakeContent = Get-Content "CMakeLists.txt" -Raw
if ($cmakeContent -match "MINIAUDIO_FOUND") {
    Write-Host "  ✓ CMakeLists.txt uses MINIAUDIO_FOUND" -ForegroundColor Green
} else {
    Write-Host "  ❌ CMakeLists.txt missing MINIAUDIO_FOUND reference" -ForegroundColor Red
    $allPassed = $false
}

if ($cmakeContent -match "external/miniaudio") {
    Write-Host "  ✓ miniaudio include directory configured" -ForegroundColor Green
} else {
    Write-Host "  ⚠ miniaudio include directory not found in CMakeLists.txt" -ForegroundColor Yellow
    $allPassed = $false
}

# Check 3: No RTAUDIO_FOUND in CMakeLists.txt
Write-Host "`n[3/5] Checking for old RtAudio references..." -ForegroundColor Yellow
if ($cmakeContent -match "RTAUDIO_FOUND") {
    Write-Host "  ⚠ WARNING: Found RTAUDIO_FOUND in CMakeLists.txt" -ForegroundColor Yellow
    Write-Host "     Should be changed to MINIAUDIO_FOUND" -ForegroundColor Yellow
    $allPassed = $false
} else {
    Write-Host "  ✓ No RTAUDIO_FOUND references" -ForegroundColor Green
}

# Check 4: .gitignore has miniaudio entry
Write-Host "`n[4/5] Checking .gitignore..." -ForegroundColor Yellow
$gitignoreContent = Get-Content ".gitignore" -Raw
if ($gitignoreContent -match "miniaudio") {
    Write-Host "  ✓ .gitignore configured for miniaudio" -ForegroundColor Green
} else {
    Write-Host "  ⚠ .gitignore missing miniaudio entry" -ForegroundColor Yellow
    Write-Host "     Add: external/miniaudio/miniaudio.h" -ForegroundColor Cyan
}

# Check 5: cmake/dependencies.cmake has miniaudio download
Write-Host "`n[5/5] Checking cmake/dependencies.cmake..." -ForegroundColor Yellow
$depsContent = Get-Content "cmake/dependencies.cmake" -Raw
if ($depsContent -match "miniaudio") {
    Write-Host "  ✓ dependencies.cmake has miniaudio configuration" -ForegroundColor Green
} else {
    Write-Host "  ❌ dependencies.cmake missing miniaudio!" -ForegroundColor Red
    $allPassed = $false
}

# Summary
Write-Host "`n========================================" -ForegroundColor Cyan
if ($allPassed) {
    Write-Host "✅ Phase 2 Verification PASSED" -ForegroundColor Green
    Write-Host "`nminiaudio is properly configured!" -ForegroundColor Green
    Write-Host "`nNext Steps:" -ForegroundColor Yellow
    Write-Host "1. Clean build directory:" -ForegroundColor White
    Write-Host "   Remove-Item -Recurse -Force out/build/x64-debug" -ForegroundColor Cyan
    Write-Host "2. Reconfigure CMake:" -ForegroundColor White
    Write-Host "   cmake -B out/build/x64-debug" -ForegroundColor Cyan
    Write-Host "3. Build project:" -ForegroundColor White
    Write-Host "   cmake --build out/build/x64-debug" -ForegroundColor Cyan
    Write-Host "`n4. If build fails, proceed to Phase 3 in migration_build_fix_plan.md" -ForegroundColor White
} else {
    Write-Host "❌ Phase 2 Verification FAILED" -ForegroundColor Red
    Write-Host "`nFix the issues above before proceeding." -ForegroundColor Yellow
}

Write-Host "`n========================================" -ForegroundColor Cyan
