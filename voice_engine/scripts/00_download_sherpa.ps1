# Run from the voice_engine directory
$ErrorActionPreference = "Stop"

Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Sherpa-ONNX Prebuilt Download" -ForegroundColor Cyan  
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""

$OutDir = "external\sherpa-onnx"

# Check if already exists
if (Test-Path "$OutDir\lib\sherpa-onnx-c-api.dll") {
    Write-Host "Already downloaded - skipping." -ForegroundColor Gray
    exit 0
}

# Use the latest known version with correct naming
$Version = "1.12.25"
$FileName = "sherpa-onnx-v$Version-win-x64-shared-MT-Release.tar.bz2" 
$Url = "https://github.com/k2-fsa/sherpa-onnx/releases/download/v$Version/$FileName"
$OutFile = "external\$FileName"

Write-Host "Downloading Sherpa-ONNX v$Version..." -ForegroundColor Cyan
Write-Host "URL: $Url" -ForegroundColor Gray

try {
    New-Item -ItemType Directory -Force -Path "external" | Out-Null
    Invoke-WebRequest -Uri $Url -OutFile $OutFile -UseBasicParsing
    Write-Host "Download complete!" -ForegroundColor Green
} catch {
    Write-Host "Download failed: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host ""
    Write-Host "Please download manually:" -ForegroundColor Yellow
    Write-Host "1. Go to: https://github.com/k2-fsa/sherpa-onnx/releases" -ForegroundColor White
    Write-Host "2. Download: $FileName" -ForegroundColor White
    Write-Host "3. Save to: $OutFile" -ForegroundColor White
    exit 1
}

# Check if we can extract with 7-Zip
$SevenZip = "C:\Program Files\7-Zip\7z.exe"
if (Test-Path $SevenZip) {
    Write-Host "Extracting with 7-Zip..." -ForegroundColor Cyan

    # Extract .tar.bz2 in two steps
    & $SevenZip x $OutFile -o"external\" -y | Out-Null
    $TarFile = $OutFile -replace "\.bz2$", ""

    if (Test-Path $TarFile) {
        & $SevenZip x $TarFile -o"external\" -y | Out-Null
        Remove-Item $TarFile -Force
    }

    # Find extracted folder and rename to sherpa-onnx
    $Extracted = Get-ChildItem -Path "external\" -Directory |
        Where-Object { $_.Name -like "sherpa-onnx-v*" } |
        Select-Object -First 1

    if ($Extracted) {
        if (Test-Path $OutDir) { Remove-Item $OutDir -Recurse -Force }
        Rename-Item $Extracted.FullName $OutDir
        Write-Host "Extracted to: $OutDir" -ForegroundColor Green
    } else {
        Write-Host "Extraction failed - folder not found" -ForegroundColor Red
        exit 1
    }

    Remove-Item $OutFile -Force

} elseif (Get-Command wsl -ErrorAction SilentlyContinue) {
    Write-Host "Extracting with WSL..." -ForegroundColor Cyan

    # Convert Windows path to WSL path
    $WslOutFile = $OutFile -replace '\\', '/' -replace 'C:', '/mnt/c'
    $WslOutDir = "external" -replace '\\', '/'

    wsl tar -xf $WslOutFile -C $WslOutDir

    # Find extracted folder and rename
    $Extracted = Get-ChildItem -Path "external\" -Directory |
        Where-Object { $_.Name -like "sherpa-onnx-v*" } |
        Select-Object -First 1

    if ($Extracted) {
        if (Test-Path $OutDir) { Remove-Item $OutDir -Recurse -Force }
        Rename-Item $Extracted.FullName $OutDir
        Write-Host "Extracted to: $OutDir" -ForegroundColor Green
    }

    Remove-Item $OutFile -Force

} else {
    Write-Host "Cannot extract .tar.bz2 file automatically." -ForegroundColor Yellow
    Write-Host "Please extract manually:" -ForegroundColor Yellow
    Write-Host "1. Install 7-Zip from https://www.7-zip.org/" -ForegroundColor White
    Write-Host "2. Or use WSL: wsl tar -xf $OutFile -C external/" -ForegroundColor White
    Write-Host "3. Rename extracted folder to: $OutDir" -ForegroundColor White
    exit 1
}

# Verify extraction
Write-Host ""
Write-Host "Verifying..." -ForegroundColor Cyan
$checks = @(
    "$OutDir\lib\sherpa-onnx-c-api.dll",
    "$OutDir\lib\sherpa-onnx-c-api.lib",
    "$OutDir\include\sherpa-onnx\c-api\c-api.h"
)

$ok = $true
foreach ($f in $checks) {
    if (Test-Path $f) {
        Write-Host "  OK  $f" -ForegroundColor Green
    } else {
        Write-Host "  MISSING: $f" -ForegroundColor Red
        $ok = $false
    }
}

if ($ok) {
    Write-Host ""
    Write-Host "SUCCESS! Sherpa-ONNX v$Version ready for use." -ForegroundColor Green
    Write-Host "You can now run: cmake --build build --target test_tts" -ForegroundColor Cyan
} else {
    Write-Host ""
    Write-Host "Some files missing. Check extraction manually." -ForegroundColor Yellow
    Write-Host "Expected structure:" -ForegroundColor Yellow
    Write-Host "  $OutDir\lib\*.dll" -ForegroundColor Gray
    Write-Host "  $OutDir\include\sherpa-onnx\c-api\c-api.h" -ForegroundColor Gray
    exit 1
}