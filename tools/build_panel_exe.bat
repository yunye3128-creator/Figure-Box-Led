@echo off
setlocal
cd /d "%~dp0.."

python -c "import PyInstaller" >nul 2>nul
if errorlevel 1 (
  echo [INFO] PyInstaller is not installed, installing...
  python -m pip install pyinstaller
  if errorlevel 1 (
    echo [ERROR] Failed to install PyInstaller. Run manually: python -m pip install pyinstaller
    pause
    exit /b 1
  )
)

python -c "import webview" >nul 2>nul
if errorlevel 1 (
  echo [INFO] pywebview is not installed, installing...
  python -m pip install pywebview
  if errorlevel 1 (
    echo [ERROR] Failed to install pywebview. Run manually: python -m pip install pywebview
    pause
    exit /b 1
  )
)

set "ROOT=%CD%"
python -m PyInstaller --noconfirm --clean --onefile --noconsole --name "ShowBoxPanel" ^
  --distpath "%ROOT%\tools\dist" ^
  --workpath "%ROOT%\build_panel_exe" ^
  --specpath "%ROOT%\build_panel_exe" ^
  --add-data "%ROOT%\tools\panel.html;." ^
  --icon "%ROOT%\tools\icon\ShowBox.ico" ^
  --collect-all webview ^
  --collect-all clr_loader ^
  --hidden-import pythonnet ^
  "%ROOT%\tools\ble_panel.py"
if errorlevel 1 (
  echo [ERROR] Build failed.
  pause
  exit /b 1
)

python -c "import os; d=os.path.join(os.getcwd(),'tools','dist'); os.replace(os.path.join(d,'ShowBoxPanel.exe'), os.path.join(d,'ShowBox\u63a7\u5236\u53f0_v2.2.0.exe'))"
if errorlevel 1 (
  echo [ERROR] Rename failed.
  pause
  exit /b 1
)

if exist "%ROOT%\build_panel_exe" rmdir /s /q "%ROOT%\build_panel_exe"
echo [OK] Built: tools\dist\ShowBox控制台_v2.2.0.exe
endlocal
