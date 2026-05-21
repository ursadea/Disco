@echo off
setlocal enabledelayedexpansion

echo ========================================
echo Disco - Clean and Full Build
echo ========================================
echo.

:: Clean build directory
echo [1/3] Cleaning build directory...
if exist "build\x64-release" (
    rmdir /s /q "build\x64-release"
    echo Build directory cleaned.
) else (
    echo Build directory does not exist, skipping clean.
)
echo.

:: Configure
echo [2/3] Configuring CMake (x64 Release)...
cmake --preset x64-release
if errorlevel 1 (
    echo CONFIGURE FAILED
    exit /b 1
)
echo.

:: Build
echo [3/3] Building all targets...
cmake --build "build\x64-release" --config Release
if errorlevel 1 (
    echo BUILD FAILED
    exit /b 1
)

echo.
echo ========================================
echo BUILD SUCCESS
echo ========================================
