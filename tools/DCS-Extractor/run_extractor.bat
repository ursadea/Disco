@echo off
REM ================================================================
REM  run_extractor.bat
REM  Double-click this to extract DCS aircraft command IDs.
REM
REM  To change the aircraft, open extract_dcs_commands.lua and
REM  edit the MODULE_NAME variable near the top.
REM
REM  Requirements:
REM    lua54.exe  — place it in the same folder as this .bat file
REM    Download:  https://luabinaries.sourceforge.net/
REM               Under "Files" pick: lua-5.5.x_Win64_bin.zip
REM               Extract lua55.exe into this folder.
REM ================================================================

echo ============================================
echo  DCS Command ID Extractor
echo ============================================
echo.

REM Check lua54.exe exists alongside this script
if not exist "%~dp0lua55.exe" (
    echo ERROR: lua55.exe not found in:
    echo        %~dp0
    echo.
    echo Download it from:
    echo   https://luabinaries.sourceforge.net/
    echo   Pick the Windows 64-bit bin zip and extract lua55.exe here.
    echo.
    pause
    exit /b 1
)

REM Run the extractor — output files appear in this same folder
"%~dp0lua55.exe" "%~dp0extract_dcs_commands.lua"

echo.
echo ============================================
echo  Output files (named after your module):
echo    e.g. f-4e_commands.json  (for your app)
echo         f-4e_commands.csv   (open in Excel)
echo ============================================
echo.
pause
