$ErrorActionPreference = "Stop"

$Url = "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/silero_vad.onnx"
$Out = "models\asr\silero_vad.onnx"

New-Item -ItemType Directory -Force -Path "models\asr" | Out-Null

if (Test-Path $Out) {
    Write-Host "Silero VAD already downloaded." -ForegroundColor Gray
    exit 0
}

Write-Host "Downloading Silero VAD (~2 MB)..." -ForegroundColor Cyan
try {
    Invoke-WebRequest -Uri $Url -OutFile $Out -UseBasicParsing
} catch {
    Write-Host "Download failed: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

if (Test-Path $Out) {
    $kb = [int]((Get-Item $Out).Length / 1KB)
    Write-Host "OK  silero_vad.onnx  ($kb KB)" -ForegroundColor Green
} else {
    Write-Host "FAILED" -ForegroundColor Red
    exit 1
}