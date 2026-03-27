# Download Silero VAD Model for ASR
# This script downloads the Silero VAD model required for voice activity detection
$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RepoRoot = Split-Path -Parent $ScriptDir
$OutDir   = Join-Path $RepoRoot "models\asr"

$VadUrl = "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/silero_vad.onnx"
$VadFile = Join-Path $OutDir "silero_vad.onnx"

Write-Host "===============================================" -ForegroundColor Cyan
Write-Host "  Downloading Silero VAD Model" -ForegroundColor Cyan
Write-Host "===============================================" -ForegroundColor Cyan

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

if (Test-Path $VadFile) {
    Write-Host "VAD model already exists." -ForegroundColor Green
    Write-Host "  Path: $VadFile"
    exit 0
}

Write-Host "Downloading Silero VAD model..." -ForegroundColor Yellow
Write-Host "  URL: $VadUrl"
Write-Host "  Dest: $VadFile"

try {
    Invoke-WebRequest -Uri $VadUrl -OutFile $VadFile -UseBasicParsing
    Write-Host "Download complete." -ForegroundColor Green
    
    $fileInfo = Get-Item $VadFile
    Write-Host "  Size: $([math]::Round($fileInfo.Length / 1MB, 2)) MB"
} catch {
    Write-Host "FAILED to download: $_" -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "===============================================" -ForegroundColor Green
Write-Host "  VAD Model Ready!" -ForegroundColor Green
Write-Host "===============================================" -ForegroundColor Green