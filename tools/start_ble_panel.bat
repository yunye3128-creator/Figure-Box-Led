@echo off
setlocal
cd /d "%~dp0.."

python -c "import sys" >nul 2>nul
if errorlevel 1 (
  echo [ERROR] Python 3 not found. Install Python 3.9+ and enable "Add python.exe to PATH".
  pause
  exit /b 1
)

python -c "import bleak" >nul 2>nul
if errorlevel 1 (
  echo [INFO] bleak is not installed, installing...
  python -m pip install bleak
  if errorlevel 1 (
    echo [ERROR] Failed to install bleak. Run manually: python -m pip install bleak
    pause
    exit /b 1
  )
)

python tools\ble_panel.py %*
if errorlevel 1 pause
