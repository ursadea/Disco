param(
    [string]$Generator = "Visual Studio 18 2026",
    [string]$BuildDir = "build"
)
$ErrorActionPreference = "Stop"
if (Test-Path $BuildDir) { Remove-Item $BuildDir -Recurse -Force -ErrorAction SilentlyContinue }
if ($Generator -like "*Ninja*") {
    cmake -B $BuildDir -G $Generator -DCMAKE_BUILD_TYPE=Release -S .
} else {
    cmake -B $BuildDir -G $Generator -A x64 -S .
}
