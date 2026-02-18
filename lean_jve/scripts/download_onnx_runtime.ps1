Write-Host "Downloading ONNX Runtime..." -ForegroundColor Cyan

$OrtVersion = "1.17.1"
$OrtUrl = "https://github.com/microsoft/onnxruntime/releases/download/v$OrtVersion/onnxruntime-win-x64-$OrtVersion.zip"
$OrtZip = "lean_jve/external/onnxruntime.zip"
$OrtDir = "lean_jve/external/onnxruntime"

New-Item -ItemType Directory -Force -Path $OrtDir | Out-Null

if (Test-Path "$OrtDir/lib/onnxruntime.dll") {
    Write-Host "  Already exists" -ForegroundColor Gray
    exit 0
}

Write-Host "  Downloading..." -ForegroundColor Yellow
Invoke-WebRequest -Uri $OrtUrl -OutFile $OrtZip -UseBasicParsing

Write-Host "  Extracting..." -ForegroundColor Yellow
Expand-Archive -Path $OrtZip -DestinationPath $OrtDir -Force

$extractedDir = Get-ChildItem -Path $OrtDir -Directory -Filter "onnxruntime-win-x64-$OrtVersion" -ErrorAction SilentlyContinue | Select-Object -First 1
if ($extractedDir) {
    Get-ChildItem -Path $extractedDir.FullName | Move-Item -Destination $OrtDir -Force
    Remove-Item $extractedDir.FullName -Recurse -Force
}
Remove-Item $OrtZip -Force

Write-Host "  [32mONNX Runtime installed[0m" -ForegroundColor Green

if (Test-Path "$OrtDir/lib/onnxruntime.dll") {
    Write-Host "[32mVerification passed[0m" -ForegroundColor Green
} else {
    Write-Host "[31mVerification failed[0m" -ForegroundColor Red
    exit 1
}
