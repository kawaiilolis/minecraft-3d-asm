@echo off
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1"
if errorlevel 1 (
  echo BUILD FAILED
  exit /b 1
)
echo Build complete. Run run.bat
