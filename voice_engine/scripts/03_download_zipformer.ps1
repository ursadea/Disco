$ErrorActionPreference = "Stop"

$Base    = "https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models"
$Name    = "sherpa-onnx-zipformer-en-2023-04-01"
$OutDir  = "models\asr"
$TarFile = "$OutDir\$Name.tar.bz2"
$TargetDir = "$OutDir\$Name"

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

if (Test-Path "$TargetDir\tokens.txt") {
    Write-Host "Zipformer already downloaded." -ForegroundColor Gray
    exit 0
}

Write-Host "Downloading Zipformer English model archive (~35 MB)..." -ForegroundColor Cyan
Write-Host "URL: $Base/$Name.tar.bz2" -ForegroundColor Gray

try {
    Invoke-WebRequest -Uri "$Base/$Name.tar.bz2" -OutFile $TarFile -UseBasicParsing
} catch {
    Write-Host "Download failed: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

Write-Host "Download complete. Extracting..." -ForegroundColor Cyan

# Use 7-Zip since we know it's available
$SevenZip = "C:\Program Files\7-Zip\7z.exe"
if (Test-Path $SevenZip) {
    # 7-zip handles .tar.bz2 in two passes
    & $SevenZip x $TarFile -o"$OutDir\" -y | Out-Null
    $TarOnly = $TarFile -replace "\.bz2$", ""
    if (Test-Path $TarOnly) {
        & $SevenZip x $TarOnly -o"$OutDir\" -y | Out-Null
        Remove-Item $TarOnly -Force
    }
} else {
    Write-Host "7-Zip not found. Please extract $TarFile manually to $OutDir\" -ForegroundColor Yellow
    exit 1
}

Remove-Item $TarFile -Force -ErrorAction SilentlyContinue

# Verify extraction
Write-Host ""
Write-Host "Verifying..." -ForegroundColor Cyan

$checks = @(
    "$TargetDir\encoder-epoch-99-avg-1.int8.onnx",
    "$TargetDir\decoder-epoch-99-avg-1.int8.onnx",
    "$TargetDir\joiner-epoch-99-avg-1.int8.onnx",
    "$TargetDir\tokens.txt"
)

$ok = $true
foreach ($f in $checks) {
    if (Test-Path $f) {
        $kb = [int]((Get-Item $f).Length / 1KB)
        Write-Host "  OK  $f  ($kb KB)" -ForegroundColor Green
    } else {
        Write-Host "  MISSING: $f" -ForegroundColor Red
        $ok = $false
    }
}

if ($ok) {
    Write-Host ""
    Write-Host "SUCCESS! Zipformer model ready at $TargetDir" -ForegroundColor Green
} else {
    Write-Host ""
    Write-Host "Extraction incomplete. Check manually." -ForegroundColor Yellow
}