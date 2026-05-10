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

# Extract the .tar.bz2
# Discovery order: 7z in PATH → 7z at default install location → cmake -E tar
$SevenZip = $null
$cmd7z = Get-Command 7z -ErrorAction SilentlyContinue
if ($cmd7z) {
    $SevenZip = $cmd7z.Source
} elseif (Test-Path "C:\Program Files\7-Zip\7z.exe") {
    $SevenZip = "C:\Program Files\7-Zip\7z.exe"
}

if ($SevenZip) {
    Write-Host "Extracting with 7-Zip ($SevenZip)..." -ForegroundColor Yellow

    # Extract the .tar.bz2 in two steps: first decompress .bz2, then extract .tar
    $TarOnly = $TarFile -replace "\.bz2$", ""

    & $SevenZip x $TarFile -o"$OutDir\" -y | Out-Null
    if (Test-Path $TarOnly) {
        & $SevenZip x $TarOnly -o"$OutDir\" -y | Out-Null
        Remove-Item $TarOnly -Force
    }
    Remove-Item $TarFile -Force

    Write-Host "Extraction complete." -ForegroundColor Green
} else {
    # Fallback: cmake -E tar handles .tar.bz2 natively and is always available
    $cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmakeCmd) {
        Write-Host "Extracting with cmake -E tar..." -ForegroundColor Yellow
        & cmake -E tar xjf $TarFile --directory="$OutDir"
        if ($LASTEXITCODE -eq 0) {
            Remove-Item $TarFile -Force
            Write-Host "Extraction complete." -ForegroundColor Green
        } else {
            Write-Host "cmake tar extraction failed (exit $LASTEXITCODE)." -ForegroundColor Red
            exit 1
        }
    } else {
        Write-Host "No extraction tool found. Install 7-Zip (https://www.7-zip.org/) or ensure cmake is in PATH." -ForegroundColor Red
        exit 1
    }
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