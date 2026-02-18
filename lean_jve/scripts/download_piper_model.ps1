Write-Host "Downloading Piper TTS Model..." -ForegroundColor Cyan

$ModelDir = "lean_jve/models/tts"
New-Item -ItemType Directory -Force -Path $ModelDir | Out-Null

$BaseUrl = "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium"
$ModelFile = "$ModelDir/en_US-lessac-medium.onnx"
$ConfigFile = "$ModelDir/en_US-lessac-medium.onnx.json"

if ((Test-Path $ModelFile) -and (Test-Path $ConfigFile)) {
    Write-Host "  Already exists" -ForegroundColor Gray
} else {
    Write-Host "  Downloading model (~63MB)..." -ForegroundColor Yellow
    Invoke-WebRequest -Uri "$BaseUrl/en_US-lessac-medium.onnx" -OutFile $ModelFile -UseBasicParsing

    Write-Host "  Downloading config..." -ForegroundColor Yellow
    Invoke-WebRequest -Uri "$BaseUrl/en_US-lessac-medium.onnx.json" -OutFile $ConfigFile -UseBasicParsing

    Write-Host "  [32mPiper model downloaded[0m" -ForegroundColor Green
}

Write-Host "  Extracting phoneme map..." -ForegroundColor Yellow

$config = Get-Content $ConfigFile -Raw | ConvertFrom-Json
$phonemeMap = $config.phoneme_id_map

$headerContent = "#pragma once`n"
$headerContent += "#include <unordered_map>`n"
$headerContent += "#include <string>`n`n"
$headerContent += "namespace LeanJVE {`n`n"
$headerContent += "// Auto-generated from model config`n"
$headerContent += "const std::unordered_map<std::string, int64_t> PHONEME_TO_ID = {`n"

foreach ($entry in $phonemeMap.PSObject.Properties) {
    $phoneme = $entry.Name
    $phonemeEscaped = $phoneme -replace '\\', '\\' -replace '"', '\"'
    $id = $entry.Value
    $headerContent += "    {`"$phonemeEscaped`", $id},`n"
}

$headerContent += "};`n`n"
$headerContent += "// Special tokens`n"
$headerContent += "const int64_t BOS_ID = $($phonemeMap.'^');`n"
$headerContent += "const int64_t EOS_ID = $($phonemeMap.'$');`n"
$headerContent += "const int64_t PAD_ID = $($phonemeMap.'_');`n`n"
$headerContent += "} // namespace LeanJVE`n"

New-Item -ItemType Directory -Force -Path "lean_jve/include/lean_jve" | Out-Null
Set-Content -Path "lean_jve/include/lean_jve/phoneme_map.h" -Value $headerContent -NoNewline
Write-Host "  [32mPhoneme map generated[0m" -ForegroundColor Green
