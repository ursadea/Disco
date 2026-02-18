Write-Host "Generating phoneme_map.h from model config..." -ForegroundColor Cyan

$ConfigPath = "external/piper_model/en_US-joe-medium.onnx.json"
$OutputPath = "lean_jve/include/lean_jve/phoneme_map.h"

Write-Host "  Reading: $ConfigPath" -ForegroundColor Yellow

# Read the JSON file as text (to handle duplicate keys)
$jsonText = Get-Content $ConfigPath -Raw

# Find the phoneme_id_map section
$startIdx = $jsonText.IndexOf('"phoneme_id_map": {')
if ($startIdx -eq -1) {
    Write-Host "Error: Could not find phoneme_id_map in JSON" -ForegroundColor Red
    exit 1
}

$startIdx = $jsonText.IndexOf('{', $startIdx)
$depth = 1
$endIdx = $startIdx + 1

# Find matching closing brace
while ($depth -gt 0 -and $endIdx -lt $jsonText.Length) {
    $char = $jsonText[$endIdx]
    if ($char -eq '{') { $depth++ }
    if ($char -eq '}') { $depth-- }
    $endIdx++
}

$phonemeMapSection = $jsonText.Substring($startIdx + 1, $endIdx - $startIdx - 2)

# Parse phoneme entries using regex
$phonemeEntries = [regex]::Matches($phonemeMapSection, '"([^"]+)":\s*\[\s*(\d+)\s*\]')

Write-Host "  Found $($phonemeEntries.Count) phoneme entries" -ForegroundColor Green

# Build the C++ header
$headerContent = @"
#pragma once
#include <unordered_map>
#include <string>

namespace LeanJVE {

// Auto-generated from $ConfigPath
// Total phonemes: $($phonemeEntries.Count)
const std::unordered_map<std::string, int64_t> PHONEME_TO_ID = {
"@

# Add each phoneme entry
$bosId = -1
$eosId = -1
$padId = -1

foreach ($match in $phonemeEntries) {
    $phoneme = $match.Groups[1].Value
    $id = [int]$match.Groups[2].Value
    
    # Track special tokens
    if ($phoneme -eq "^") { $bosId = $id }
    if ($phoneme -eq "`$") { $eosId = $id }
    if ($phoneme -eq "_") { $padId = $id }
    
    # Escape special characters for C++
    $phonemeEscaped = $phoneme
    $phonemeEscaped = $phonemeEscaped -replace '\\', '\\'
    $phonemeEscaped = $phonemeEscaped -replace '"', '\"'
    
    $headerContent += "`n    {`"$phonemeEscaped`", $id},"
}

# Remove trailing comma and close the map
$headerContent = $headerContent.TrimEnd(',')

$headerContent += @"

};

// Special tokens
const int64_t PAD_ID = $padId;
const int64_t BOS_ID = $bosId;
const int64_t EOS_ID = $eosId;

} // namespace LeanJVE
"@

# Write the header file
New-Item -ItemType Directory -Force -Path (Split-Path $OutputPath -Parent) | Out-Null
$headerContent | Out-File -FilePath $OutputPath -Encoding UTF8 -NoNewline

Write-Host ""
Write-Host "Generated phoneme_map.h" -ForegroundColor Green
Write-Host "  Output: $OutputPath" -ForegroundColor Cyan
Write-Host "  Phonemes: $($phonemeEntries.Count)" -ForegroundColor Cyan
Write-Host "  PAD_ID: $padId" -ForegroundColor Cyan
Write-Host "  BOS_ID: $bosId" -ForegroundColor Cyan
Write-Host "  EOS_ID: $eosId" -ForegroundColor Cyan

# Show a sample of the phonemes
Write-Host ""
Write-Host "Sample phonemes:" -ForegroundColor Yellow
$sample = $phonemeEntries | Select-Object -First 10
foreach ($match in $sample) {
    $phoneme = $match.Groups[1].Value
    $id = $match.Groups[2].Value
    Write-Host "  '$phoneme' -> $id"
}
Write-Host "  ..."

Write-Host ""
Write-Host "Done! Rebuild the project to use the new phoneme map." -ForegroundColor Green
