# Phase 3 Verification Script
Write-Host "========================================" -ForegroundColor Cyan
Write-Host "Phase 3: Audio Subsystem Verification" -ForegroundColor Cyan
Write-Host "========================================`n" -ForegroundColor Cyan

$allPassed = $true

# Check 1: miniaudio_impl.cpp exists
Write-Host "[1/6] Checking miniaudio_impl.cpp..." -ForegroundColor Yellow
if (Test-Path "src/audio/miniaudio_impl.cpp") {
    Write-Host "  OK miniaudio_impl.cpp exists" -ForegroundColor Green
} else {
    Write-Host "  FAIL miniaudio_impl.cpp NOT FOUND!" -ForegroundColor Red
    $allPassed = $false
}

# Check 2: miniaudio_impl.cpp in CMakeLists.txt
Write-Host "`n[2/6] Checking CMakeLists.txt..." -ForegroundColor Yellow
$cmakeContent = Get-Content "CMakeLists.txt" -Raw
if ($cmakeContent -match "miniaudio_impl\.cpp") {
    Write-Host "  OK miniaudio_impl.cpp in CMakeLists.txt" -ForegroundColor Green
} else {
    Write-Host "  FAIL miniaudio_impl.cpp not in CMakeLists.txt" -ForegroundColor Red
    $allPassed = $false
}

# Check 3: No MINIAUDIO_IMPLEMENTATION in headers
Write-Host "`n[3/6] Checking for MINIAUDIO_IMPLEMENTATION in headers..." -ForegroundColor Yellow
$headers = Get-ChildItem -Path "src/audio" -Filter "*.h"
$foundInHeaders = $false
foreach ($header in $headers) {
    if (Select-String -Path $header.FullName -Pattern "MINIAUDIO_IMPLEMENTATION" -Quiet) {
        Write-Host "  FAIL Found MINIAUDIO_IMPLEMENTATION in $($header.Name)" -ForegroundColor Red
        $foundInHeaders = $true
        $allPassed = $false
    }
}
if (-not $foundInHeaders) {
    Write-Host "  OK No MINIAUDIO_IMPLEMENTATION in headers" -ForegroundColor Green
}

# Check 4: No MINIAUDIO_IMPLEMENTATION in other .cpp files
Write-Host "`n[4/6] Checking for MINIAUDIO_IMPLEMENTATION in .cpp files..." -ForegroundColor Yellow
$cppFiles = Get-ChildItem -Path "src/audio" -Filter "*.cpp" | Where-Object { $_.Name -ne "miniaudio_impl.cpp" }
$foundInOtherCpp = $false
foreach ($cpp in $cppFiles) {
    if (Select-String -Path $cpp.FullName -Pattern "MINIAUDIO_IMPLEMENTATION" -Quiet) {
        Write-Host "  FAIL Found MINIAUDIO_IMPLEMENTATION in $($cpp.Name)" -ForegroundColor Red
        $foundInOtherCpp = $true
        $allPassed = $false
    }
}
if (-not $foundInOtherCpp) {
    Write-Host "  OK MINIAUDIO_IMPLEMENTATION only in miniaudio_impl.cpp" -ForegroundColor Green
}

# Check 5: Headers include miniaudio.h
Write-Host "`n[5/6] Checking headers include miniaudio.h..." -ForegroundColor Yellow
$headersWithMiniaudio = 0
foreach ($header in $headers) {
    if (Select-String -Path $header.FullName -Pattern '#include "miniaudio.h"' -Quiet) {
        $headersWithMiniaudio++
    }
}
if ($headersWithMiniaudio -ge 3) {
    Write-Host "  OK $headersWithMiniaudio headers include miniaudio.h" -ForegroundColor Green
} else {
    Write-Host "  WARN Only $headersWithMiniaudio headers include miniaudio.h (expected 3+)" -ForegroundColor Yellow
}

# Check 6: No pointer types (ma_device*, ma_context*)
Write-Host "`n[6/6] Checking for pointer types..." -ForegroundColor Yellow
$foundPointers = $false
foreach ($header in $headers) {
    if (Select-String -Path $header.FullName -Pattern "ma_device\s*\*|ma_context\s*\*" -Quiet) {
        Write-Host "  FAIL Found pointer types in $($header.Name)" -ForegroundColor Red
        $foundPointers = $true
        $allPassed = $false
    }
}
if (-not $foundPointers) {
    Write-Host "  OK Using value types (not pointers)" -ForegroundColor Green
}

# Summary
Write-Host "`n========================================" -ForegroundColor Cyan
if ($allPassed) {
    Write-Host "PASS Phase 3 Verification PASSED" -ForegroundColor Green
    Write-Host "`nAudio subsystem properly configured!" -ForegroundColor Green
    Write-Host "`nNext Steps:" -ForegroundColor Yellow
    Write-Host "1. Clean build:" -ForegroundColor White
    Write-Host "   Remove-Item -Recurse -Force out/build/x64-debug" -ForegroundColor Cyan
    Write-Host "2. Configure:" -ForegroundColor White
    Write-Host "   cmake -B out/build/x64-debug" -ForegroundColor Cyan
    Write-Host "3. Build:" -ForegroundColor White
    Write-Host "   cmake --build out/build/x64-debug" -ForegroundColor Cyan
    Write-Host "`n4. If fails, continue with Phase 4-5 of migration plan" -ForegroundColor White
} else {
    Write-Host "FAIL Phase 3 Verification FAILED" -ForegroundColor Red
    Write-Host "`nFix the issues above before building." -ForegroundColor Yellow
}
Write-Host "`n========================================" -ForegroundColor Cyan
