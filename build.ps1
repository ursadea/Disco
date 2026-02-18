# ========================================
# Jester Voice Control System
# Build Script
# ========================================

param(
    [string]$BuildDir = "build",
    [ValidateSet("Debug", "Release", "RelWithDebInfo", "MinSizeRel")]
    [string]$Config = "Release",
    [string]$Target = "",
    [switch]$Clean,
    [int]$Jobs = 0
)

$ErrorActionPreference = "Stop"

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "Jester Voice Control System" -ForegroundColor Cyan
Write-Host "Build Script" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

# Check if build directory exists
if (-not (Test-Path $BuildDir)) {
    Write-Host "Build directory not found. Running configuration..." -ForegroundColor Yellow
    Write-Host ""
    .\configure.ps1 -BuildDir $BuildDir -BuildType $Config
    Write-Host ""
}

# Clean if requested
if ($Clean) {
    Write-Host "Cleaning build..." -ForegroundColor Yellow
    cmake --build $BuildDir --config $Config --target clean
}

Write-Host "Building..." -ForegroundColor Cyan
Write-Host "  Config: $Config" -ForegroundColor White
if ($Target) {
    Write-Host "  Target: $Target" -ForegroundColor White
}
Write-Host ""

# Build command
$BuildCmd = "cmake --build $BuildDir --config $Config"

if ($Target) {
    $BuildCmd += " --target $Target"
}

if ($Jobs -gt 0) {
    $BuildCmd += " -j $Jobs"
}

Write-Host "Executing: $BuildCmd" -ForegroundColor Gray
Write-Host ""

Invoke-Expression $BuildCmd

if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "Build FAILED" -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "========================================" -ForegroundColor Green
Write-Host "Build SUCCESSFUL" -ForegroundColor Green
Write-Host "========================================" -ForegroundColor Green
Write-Host ""

# Show output locations
Write-Host "Output locations:" -ForegroundColor Cyan
if (Test-Path "$BuildDir\bin\$Config") {
    Write-Host "  Executables: $BuildDir\bin\$Config" -ForegroundColor White
    $exes = Get-ChildItem "$BuildDir\bin\$Config\*.exe" -ErrorAction SilentlyContinue
    foreach ($exe in $exes) {
        Write-Host "    - $($exe.Name)" -ForegroundColor Gray
    }
}
if (Test-Path "$BuildDir\lib\$Config") {
    Write-Host "  Libraries:   $BuildDir\lib\$Config" -ForegroundColor White
}
Write-Host ""
