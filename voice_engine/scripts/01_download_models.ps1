# Download Voice Models for Disco
# Run this after downloading Sherpa-ONNX

$ErrorActionPreference = "Stop"

Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Disco Voice Models Downloader" -ForegroundColor Cyan  
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""

$ModelsDir = "voice_engine\models"
$AsrDir = "$ModelsDir\asr"
$TtsDir = "$ModelsDir\tts"

# Create directories
New-Item -ItemType Directory -Force -Path $AsrDir | Out-Null
New-Item -ItemType Directory -Force -Path $TtsDir | Out-Null

# ============================================================================
# Download VAD Model
# ============================================================================
$VadFile = "$AsrDir\silero_vad.onnx"
if (Test-Path $VadFile) {
    Write-Host "VAD model already downloaded" -ForegroundColor Gray
} else {
    Write-Host "Downloading VAD model..." -ForegroundColor Cyan
    $VadUrl = "https://github.com/snakers4/silero-vad/raw/master/src/silero_vad/data/silero_vad.onnx"
    Invoke-WebRequest -Uri $VadUrl -OutFile $VadFile -UseBasicParsing
    Write-Host "✓ VAD model downloaded" -ForegroundColor Green
}

# ============================================================================
# Download ASR Model (Zipformer)
# ============================================================================
$ZipformerDir = "$AsrDir\sherpa-onnx-zipformer-en-2023-04-01"
if (Test-Path $ZipformerDir) {
    Write-Host "ASR model already downloaded" -ForegroundColor Gray
} else {
    Write-Host "Downloading ASR model (Zipformer)..." -ForegroundColor Cyan
    Write-Host "This may take a few minutes..." -ForegroundColor Yellow
    
    $AsrFile = "$AsrDir\sherpa-onnx-zipformer-en-2023-04-01.tar.bz2"
    $AsrUrl = "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/sherpa-onnx-zipformer-en-2023-04-01.tar.bz2"
    
    Invoke-WebRequest -Uri $AsrUrl -OutFile $AsrFile -UseBasicParsing
    Write-Host "✓ Downloaded" -ForegroundColor Green
    
    # Extract
    Write-Host "Extracting ASR model..." -ForegroundColor Cyan
    $SevenZip = "C:\Program Files\7-Zip\7z.exe"
    
    if (Test-Path $SevenZip) {
        & $SevenZip x $AsrFile -o"$AsrDir\" -y | Out-Null
        $TarFile = $AsrFile -replace "\.bz2$", ""
        if (Test-Path $TarFile) {
            & $SevenZip x $TarFile -o"$AsrDir\" -y | Out-Null
            Remove-Item $TarFile -Force
        }
        Remove-Item $AsrFile -Force
        Write-Host "✓ ASR model extracted" -ForegroundColor Green
    } elseif (Get-Command wsl -ErrorAction SilentlyContinue) {
        $WslFile = $AsrFile -replace '\\', '/' -replace 'C:', '/mnt/c'
        $WslDir = $AsrDir -replace '\\', '/' -replace 'C:', '/mnt/c'
        wsl tar -xf $WslFile -C $WslDir
        Remove-Item $AsrFile -Force
        Write-Host "✓ ASR model extracted" -ForegroundColor Green
    } else {
        Write-Host "ERROR: Cannot extract .tar.bz2" -ForegroundColor Red
        Write-Host "Install 7-Zip or use WSL" -ForegroundColor Yellow
        exit 1
    }
}

# ============================================================================
# Download TTS Model (Piper - Joe Medium)
# ============================================================================
$TtsModelDir = "$TtsDir\vits-piper-en_US-joe-medium"
if (Test-Path $TtsModelDir) {
    Write-Host "TTS model already downloaded" -ForegroundColor Gray
} else {
    Write-Host "Downloading TTS model (Piper Joe)..." -ForegroundColor Cyan
    Write-Host "This may take a few minutes..." -ForegroundColor Yellow
    
    $TtsFile = "$TtsDir\vits-piper-en_US-joe-medium.tar.bz2"
    $TtsUrl = "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models/vits-piper-en_US-joe-medium.tar.bz2"
    
    Invoke-WebRequest -Uri $TtsUrl -OutFile $TtsFile -UseBasicParsing
    Write-Host "✓ Downloaded" -ForegroundColor Green
    
    # Extract
    Write-Host "Extracting TTS model..." -ForegroundColor Cyan
    $SevenZip = "C:\Program Files\7-Zip\7z.exe"
    
    if (Test-Path $SevenZip) {
        & $SevenZip x $TtsFile -o"$TtsDir\" -y | Out-Null
        $TarFile = $TtsFile -replace "\.bz2$", ""
        if (Test-Path $TarFile) {
            & $SevenZip x $TarFile -o"$TtsDir\" -y | Out-Null
            Remove-Item $TarFile -Force
        }
        Remove-Item $TtsFile -Force
        Write-Host "✓ TTS model extracted" -ForegroundColor Green
    } elseif (Get-Command wsl -ErrorAction SilentlyContinue) {
        $WslFile = $TtsFile -replace '\\', '/' -replace 'C:', '/mnt/c'
        $WslDir = $TtsDir -replace '\\', '/' -replace 'C:', '/mnt/c'
        wsl tar -xf $WslFile -C $WslDir
        Remove-Item $TtsFile -Force
        Write-Host "✓ TTS model extracted" -ForegroundColor Green
    } else {
        Write-Host "ERROR: Cannot extract .tar.bz2" -ForegroundColor Red
        Write-Host "Install 7-Zip or use WSL" -ForegroundColor Yellow
        exit 1
    }
}

# ============================================================================
# Verify
# ============================================================================
Write-Host ""
Write-Host "Verifying models..." -ForegroundColor Cyan

$checks = @(
    "$VadFile",
    "$ZipformerDir\encoder-epoch-99-avg-1.int8.onnx",
    "$ZipformerDir\decoder-epoch-99-avg-1.int8.onnx",
    "$ZipformerDir\joiner-epoch-99-avg-1.int8.onnx",
    "$ZipformerDir\tokens.txt",
    "$TtsModelDir\en_US-joe-medium.onnx",
    "$TtsModelDir\tokens.txt",
    "$TtsModelDir\espeak-ng-data"
)

$ok = $true
foreach ($file in $checks) {
    if (Test-Path $file) {
        Write-Host "  ✓ " -NoNewline -ForegroundColor Green
        Write-Host $file
    } else {
        Write-Host "  ✗ MISSING: " -NoNewline -ForegroundColor Red
        Write-Host $file
        $ok = $false
    }
}

if ($ok) {
    Write-Host ""
    Write-Host "SUCCESS! All voice models ready." -ForegroundColor Green
    Write-Host "You can now run: .\out\build\x64-debug\bin\Debug\voice_integration_demo.exe" -ForegroundColor Cyan
} else {
    Write-Host ""
    Write-Host "Some models are missing. Check extraction." -ForegroundColor Yellow
    exit 1
}
