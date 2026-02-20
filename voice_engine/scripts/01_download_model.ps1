$ErrorActionPreference = "Stop"

$ModelBase = "https://github.com/k2-fsa/sherpa-onnx/releases/download/tts-models"
$ModelName = "vits-piper-en_US-joe-medium"  # Male voice, medium quality
$OutDir    = "models\tts"

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$TarFile = "$OutDir\$ModelName.tar.bz2"

if (Test-Path "$OutDir\$ModelName\en_US-joe-medium.onnx") {
    Write-Host "Model already downloaded." -ForegroundColor Gray
    exit 0
}

Write-Host "Downloading $ModelName (~70MB)..." -ForegroundColor Cyan
Write-Host "URL: $ModelBase/$ModelName.tar.bz2" -ForegroundColor Gray

try {
    Invoke-WebRequest -Uri "$ModelBase/$ModelName.tar.bz2" -OutFile $TarFile -UseBasicParsing
} catch {
    Write-Host "Download failed: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host "Please download manually from:" -ForegroundColor Yellow
    Write-Host "$ModelBase/$ModelName.tar.bz2" -ForegroundColor White
    exit 1
}

Write-Host "Extracting..." -ForegroundColor Cyan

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

Remove-Item $TarFile -ErrorAction SilentlyContinue

Write-Host ""
Write-Host "Verifying model..." -ForegroundColor Cyan
$checks = @(
    "$OutDir\$ModelName\en_US-joe-medium.onnx",
    "$OutDir\$ModelName\tokens.txt",
    "$OutDir\$ModelName\espeak-ng-data\phontab"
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
    Write-Host "SUCCESS! Piper model ready for use." -ForegroundColor Green
} else {
    Write-Host ""
    Write-Host "Model extraction incomplete. Check manually." -ForegroundColor Yellow
}