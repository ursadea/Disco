@echo off
setlocal

:: Find VS 2026
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -version "[18.0,19.0)" -prerelease -property installationPath`) do (
    set "VSINSTALLDIR=%%i"
)

if not defined VSINSTALLDIR (
    echo ERROR: Visual Studio 2026 not found
    exit /b 1
)

:: Set up x64 environment
call "%VSINSTALLDIR%\VC\Auxiliary\Build\vcvars64.bat"

:: Navigate to project
cd /d %~dp0

:: Configure
echo Configuring Release build with console output enabled...
cmake --preset x64-release
if errorlevel 1 (
    echo Configuration failed!
    pause
    exit /b 1
)

:: Build
echo Building...
cmake --build out/build/x64-release
if errorlevel 1 (
    echo Build failed!
    pause
    exit /b 1
)

echo.
echo Build successful!
echo Executable: out\build\x64-release\bin\DiscoFlightAssistant.exe
pause
