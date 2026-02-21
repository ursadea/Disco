# Disco Rebrand Script - Comprehensive
# Phase 2: Rename files and update namespaces

Write-Host "===============================================" -ForegroundColor Cyan
Write-Host "Disco Rebrand - File and Namespace Update" -ForegroundColor Cyan
Write-Host "===============================================" -ForegroundColor Cyan
Write-Host ""

# Step 1: Rename main source files
Write-Host "[1/5] Renaming main source files..." -ForegroundColor Yellow

if (Test-Path "JesterVoiceControlSystem.cpp") {
    Move-Item "JesterVoiceControlSystem.cpp" "DiscoFlightAssistant.cpp" -Force
    Write-Host "  ✓ Renamed JesterVoiceControlSystem.cpp → DiscoFlightAssistant.cpp" -ForegroundColor Green
} else {
    Write-Host "  ✓ Files already renamed" -ForegroundColor Green
}

if (Test-Path "JesterVoiceControlSystem.h") {
    Move-Item "JesterVoiceControlSystem.h" "DiscoFlightAssistant.h" -Force
    Write-Host "  ✓ Renamed JesterVoiceControlSystem.h → DiscoFlightAssistant.h" -ForegroundColor Green
}

# Step 2: Update namespaces in all source files
Write-Host ""
Write-Host "[2/5] Updating namespaces (jester → disco)..." -ForegroundColor Yellow

$sourceFiles = Get-ChildItem -Path "src" -Include "*.cpp","*.h" -Recurse
$testFiles = Get-ChildItem -Path "tests" -Include "*.cpp","*.h" -Recurse
$allFiles = $sourceFiles + $testFiles

$filesChanged = 0
foreach ($file in $allFiles) {
    $content = Get-Content $file.FullName -Raw
    $originalContent = $content
    
    # Replace namespace declarations
    $content = $content -replace 'namespace jester\s*{', 'namespace disco {'
    $content = $content -replace 'namespace jester', 'namespace disco'
    
    # Replace namespace usage
    $content = $content -replace 'jester::', 'disco::'
    $content = $content -replace 'using namespace jester', 'using namespace disco'
    
    # Only save if changed
    if ($content -ne $originalContent) {
        $content | Set-Content $file.FullName -NoNewline
        $filesChanged++
    }
}

Write-Host "  ✓ Updated $filesChanged files" -ForegroundColor Green

# Step 3: Update include guards
Write-Host ""
Write-Host "[3/5] Updating include guards (JESTER_ → DISCO_)..." -ForegroundColor Yellow

$headerFiles = Get-ChildItem -Path "src" -Include "*.h" -Recurse

$guardsChanged = 0
foreach ($file in $headerFiles) {
    $content = Get-Content $file.FullName -Raw
    $originalContent = $content
    
    # Update include guards
    $content = $content -replace '#ifndef JESTER_', '#ifndef DISCO_'
    $content = $content -replace '#define JESTER_', '#define DISCO_'
    $content = $content -replace '#endif // JESTER_', '#endif // DISCO_'
    $content = $content -replace '#endif  // JESTER_', '#endif  // DISCO_'
    
    if ($content -ne $originalContent) {
        $content | Set-Content $file.FullName -NoNewline
        $guardsChanged++
    }
}

Write-Host "  ✓ Updated $guardsChanged header guards" -ForegroundColor Green

# Step 4: Update string literals (user-facing names)
Write-Host ""
Write-Host "[4/5] Updating user-facing strings..." -ForegroundColor Yellow

$allSourceFiles = Get-ChildItem -Path "." -Include "*.cpp","*.h","*.md" -Recurse -Exclude "voice_engine","build","external",".git"

$stringsChanged = 0
foreach ($file in $allSourceFiles) {
    if ($file.FullName -match "\\(build|voice_engine|external|\\.git)\\") {
        continue
    }
    
    $content = Get-Content $file.FullName -Raw
    $originalContent = $content
    
    # Update user-facing strings
    $content = $content -replace '"Jester Voice Control System"', '"Disco Flight Assistant"'
    $content = $content -replace '"Jester Voice Control"', '"Disco Flight Assistant"'
    $content = $content -replace '"Jester"', '"Disco"'
    $content = $content -replace '\[Jester', '[Disco'
    $content = $content -replace '\(Jester', '(Disco'
    
    # Update comments
    $content = $content -replace '// Jester', '// Disco'
    $content = $content -replace '/// Jester', '/// Disco'
    $content = $content -replace '\* Jester', '* Disco'
    
    if ($content -ne $originalContent) {
        $content | Set-Content $file.FullName -NoNewline
        $stringsChanged++
    }
}

Write-Host "  ✓ Updated $stringsChanged files with user-facing strings" -ForegroundColor Green

# Step 5: Update build scripts
Write-Host ""
Write-Host "[5/5] Updating build scripts..." -ForegroundColor Yellow

$buildScripts = @("build.ps1", "quick-build.ps1", "configure.ps1")
$scriptsChanged = 0

foreach ($script in $buildScripts) {
    if (Test-Path $script) {
        $content = Get-Content $script -Raw
        $originalContent = $content
        
        $content = $content -replace 'Jester Voice Control System', 'Disco Flight Assistant'
        $content = $content -replace 'JesterVoiceControlSystem', 'DiscoFlightAssistant'
        $content = $content -replace 'jester_tests', 'disco_tests'
        
        if ($content -ne $originalContent) {
            $content | Set-Content $script -NoNewline
            $scriptsChanged++
        }
    }
}

Write-Host "  ✓ Updated $scriptsChanged build scripts" -ForegroundColor Green

Write-Host ""
Write-Host "===============================================" -ForegroundColor Cyan
Write-Host "Rebrand Complete!" -ForegroundColor Green
Write-Host "===============================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "Summary:" -ForegroundColor Yellow
Write-Host "  • Renamed main files" -ForegroundColor White
Write-Host "  • Updated $filesChanged source files (namespace)" -ForegroundColor White
Write-Host "  • Updated $guardsChanged headers (include guards)" -ForegroundColor White
Write-Host "  • Updated $stringsChanged files (user-facing strings)" -ForegroundColor White
Write-Host "  • Updated $scriptsChanged build scripts" -ForegroundColor White
Write-Host ""
Write-Host "Next steps:" -ForegroundColor Yellow
Write-Host "  1. Rebuild the project: .\build.ps1" -ForegroundColor White
Write-Host "  2. Run tests: .\build\bin\Release\disco_tests.exe" -ForegroundColor White
Write-Host "  3. Commit changes: git add -A && git commit -m 'Rebrand to Disco'" -ForegroundColor White
Write-Host ""
