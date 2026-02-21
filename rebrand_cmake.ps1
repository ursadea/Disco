# Disco Rebrand Script - Phase 1: CMakeLists.txt
# This script updates all Jester references to Disco in CMakeLists.txt

$file = "CMakeLists.txt"
$content = Get-Content $file -Raw

# Main executable name (already updated)
# $content = $content -replace 'JesterVoiceControlSystem', 'DiscoFlightAssistant'

# Test executable
$content = $content -replace 'jester_tests', 'disco_tests'

# Build options
$content = $content -replace 'JESTER_', 'DISCO_'

# Save the file
$content | Set-Content $file -NoNewline

Write-Host "✓ CMakeLists.txt updated" -ForegroundColor Green
