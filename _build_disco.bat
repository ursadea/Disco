@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
cmake --build "C:\Users\conbe\DevProjects\repos\Disco\out\build\x64-release" --config Release --target DiscoInstaller
if errorlevel 1 (
    echo INSTALLER BUILD FAILED
    exit /b 1
)
echo BUILD SUCCESS
