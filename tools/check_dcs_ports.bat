@echo off
REM Disco Flight Assistant - DCS Port Conflict Diagnostic
REM This batch file runs the PowerShell diagnostic script

echo Starting Disco Port Diagnostic...
echo.

powershell -ExecutionPolicy Bypass -File "%~dp0check_dcs_ports.ps1"

pause
