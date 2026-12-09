@echo off
setlocal
cd /d "%~dp0"
where pwsh.exe >nul 2>nul
if %errorlevel%==0 (pwsh.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0BUILD.ps1" -Target ModPlatform) else (powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0BUILD.ps1" -Target ModPlatform)
if errorlevel 1 (echo MOD PLATFORM BUILD FAILED - nothing was installed into EDF6.& pause& exit /b 1)
pause
