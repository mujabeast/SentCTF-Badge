@echo off
setlocal
cd /d "%~dp0"
python sim\lab.py
if errorlevel 1 pause
