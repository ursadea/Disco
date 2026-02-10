# Phase 4 - Step 2: Compilation Test
# This script attempts to build the project

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "Phase 4: Compilation Test" -ForegroundColor Cyan
Write-Host "========================================`n" -ForegroundColor Cyan

# Check if CMake has been configured
if (-not (Test-Path "out/build/x64-debug/CMakeCache.txt")) {
    Write-Host "ERROR CMake not configured!" -ForegroundColor Red
    Write-Host "Run ./test_phase4_configure.ps1 first" -ForegroundColor Yellow
    exit 1
}

# Attempt to build
Write-Host "[1/2] Building project..." -ForegroundColor Yellow
Write-Host "(This may take several minutes on first build)`n" -ForegroundColor Gray

$startTime = Get-Date
$buildOutput = cmake --build out/build/x64-debug --config Debug 2>&1

$buildTime = (Get-Date) - $startTime

# Check for success
$buildSuccess = $false
$errors = @()
$warnings = @()

foreach ($line in $buildOutput) {
    # Show output
    Write-Host $line
    
    # Check for success
    if ($line -match "Build succeeded" -or $line -match "build completed successfully") {
        $buildSuccess = $true
    }
    
    # Collect errors
    if ($line -match "error C\d+:" -or $line -match "error:") {
        $errors += $line
    }
    
    # Collect warnings
    if ($line -match "warning C\d+:" -or $line -match "warning:") {
        $warnings += $line
    }
}

# Summary
Write-Host "`n========================================" -ForegroundColor Cyan
Write-Host "Build Time: $($buildTime.TotalSeconds) seconds" -ForegroundColor Gray

if ($buildSuccess) {
    Write-Host "SUCCESS Build Succeeded!" -ForegroundColor Green
    
    if ($warnings.Count -gt 0) {
        Write-Host "`nWarnings: $($warnings.Count)" -ForegroundColor Yellow
        Write-Host "(Warnings are OK - can be ignored for now)" -ForegroundColor Gray
    }
    
    # Check for executables
    Write-Host "`nExecutables created:" -ForegroundColor Yellow
    $exeFound = $false
    
    if (Test-Path "out/build/x64-debug/JesterVoiceControlSystem.exe") {
        Write-Host "  JesterVoiceControlSystem.exe" -ForegroundColor Green
        $exeFound = $true
    }
    
    if (-not $exeFound) {
        Write-Host "  WARNING: No executable found" -ForegroundColor Yellow
    }
    
    Write-Host "`nNext: Create and run test program" -ForegroundColor Yellow
    Write-Host "See test_miniaudio.cpp for audio testing" -ForegroundColor Gray
    
} else {
    Write-Host "FAILED Build Failed!" -ForegroundColor Red
    
    if ($errors.Count -gt 0) {
        Write-Host "`nErrors found: $($errors.Count)" -ForegroundColor Red
        Write-Host "First 5 errors:" -ForegroundColor Yellow
        $errors | Select-Object -First 5 | ForEach-Object {
            Write-Host "  $_" -ForegroundColor Red
        }
    }
    
    Write-Host "`nNext steps:" -ForegroundColor Yellow
    Write-Host "1. Check migration_build_fix_plan.md" -ForegroundColor White
    Write-Host "2. Look for Phase 5 (Windows libraries)" -ForegroundColor White
    Write-Host "3. Or check for missing dependencies" -ForegroundColor White
}

Write-Host "========================================" -ForegroundColor Cyan
