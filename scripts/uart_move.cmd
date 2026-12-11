@echo off
cd /d "%~dp0.."
if exist "dist\Robot6DOF.exe" (
    start "" "dist\Robot6DOF.exe" --uart-move
) else if exist ".venv\Scripts\pythonw.exe" (
    start "" ".venv\Scripts\pythonw.exe" "main.py" --uart-move
) else (
    echo Chua co EXE hoac .venv. Xem README.md de cai dat va build.
    pause
    exit /b 1
)
