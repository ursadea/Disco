# Download Sherpa-ONNX Piper TTS Model
# This script downloads the correct Sherpa-ONNX converted Piper model
# with the required espeak-ng-data for phonemization
$ErrorActionPreference = "Stop"

$ModelBase = "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models"
$ModelName = "vits-piper-en_US-joe-medium"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RepoRoot = Split-Path -Parent $ScriptDir
$OutDir   = Join-Path $RepoRoot "models\tts"

Write-Host "===============================================" -ForegroundColor Cyan
Write-Host "  Downloading Piper TTS Model" -ForegroundColor Cyan
Write-Host "===============================================" -ForegroundColor Cyan

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$TarFile = Join-Path $OutDir "$ModelName.tar.bz2"

# Check if model already exists (has onnx, tokens.txt, espeak-ng-data)
$ModelFolder = Join-Path $OutDir $ModelName
$OnnxPath = Join-Path $ModelFolder "en_US-joe-medium.onnx"
$TokensPath = Join-Path $ModelFolder "tokens.txt"
$ESpeakPath = Join-Path $ModelFolder "espeak-ng-data"

if ((Test-Path $OnnxPath) -and (Test-Path $TokensPath) -and (Test-Path $ESpeakPath)) {
    Write-Host "Model already downloaded and complete." -ForegroundColor Green
    Write-Host "  ONNX:    $OnnxPath"
    Write-Host "  Tokens:  $TokensPath"
    Write-Host "  ESpeak:  $ESpeakPath"
    exit 0
}

# Download the model
Write-Host "Downloading $ModelName..." -ForegroundColor Yellow
Write-Host "  URL: $ModelBase/$ModelName.tar.bz2"
Write-Host "  Dest: $TarFile"

try {
    Invoke-WebRequest -Uri "$ModelBase/$ModelName.tar.bz2" -OutFile $TarFile -UseBasicParsing
    Write-Host "Download complete." -ForegroundColor Green
} catch {
    Write-Host "FAILED to download: $_" -ForegroundColor Red
    exit 1
}

# Extract using 7-Zip
$SevenZip = "C:\Program Files\7-Zip\7z.exe"
if (Test-Path $SevenZip) {
    Write-Host "Extracting with 7-Zip..." -ForegroundColor Yellow
    
    # Extract the .tar.bz2 in two steps
    $TarOnly = $TarFile -replace "\.bz2$", ""
    
    & $SevenZip x $TarFile -o"$OutDir\" -y | Out-Null
    if (Test-Path $TarOnly) {
        & $SevenZip x $TarOnly -o"$OutDir\" -y | Out-Null
        Remove-Item $TarOnly -Force
    }
    Remove-Item $TarFile -Force
    
    Write-Host "Extraction complete." -ForegroundColor Green
} else {
    Write-Host "7-Zip not found. Please install from https://www.7-zip.org/" -ForegroundColor Yellow
    Write-Host "Or use WSL: wsl tar xjf $TarFile -C $(Join-Path $OutDir ..)" -ForegroundColor Yellow
    exit 1
}

# Verify extracted files
Write-Host ""
Write-Host "Verifying extracted files..." -ForegroundColor Cyan

$checks = @(
    @{Path=$OnnxPath; Label="ONNX model"},
    @{Path=$TokensPath; Label="tokens.txt"},
    @{Path=$ESpeakPath; Label="espeak-ng-data"}
)

$ok = $true
foreach ($check in $checks) {
    if (Test-Path $check.Path) {
        Write-Host "  OK   $($check.Label)" -ForegroundColor Green
    } else {
        Write-Host "  MISSING: $($check.Label): $($check.Path)" -ForegroundColor Red
        $ok = $false
    }
}

if ($ok) {
    Write-Host ""
    Write-Host "===============================================" -ForegroundColor Green
    Write-Host "  TTS Model Ready!" -ForegroundColor Green
    Write-Host "===============================================" -ForegroundColor Green
    Write-Host "  Model folder: $ModelFolder"
    Write-Host ""
} else {
    Write-Host ""
    Write-Host "ERROR: Model extraction incomplete." -ForegroundColor Red
    exit 1
}