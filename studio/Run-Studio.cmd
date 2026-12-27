@echo off
setlocal
cd /d "%~dp0"
python -B preview.py
if errorlevel 1 goto failed
python -B serve.py --open
if not errorlevel 1 exit /b 0
:failed
pause
exit /b 1
