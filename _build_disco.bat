@echo off
cmake --build "C:\Users\conbe\repos\Disco\build\x64-release" --config Release --target DiscoInstaller
if errorlevel 1 (
    echo INSTALLER BUILD FAILED
    exit /b 1
)
echo BUILD SUCCESS
