@echo off
setlocal
cd /d "%~dp0"
python tools\prepare_levels.py %*
if errorlevel 1 (
  echo Import failed. No deploy performed.
  pause
  exit /b 1
)
pause
exit /b 0
