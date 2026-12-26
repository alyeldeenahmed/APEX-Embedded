@echo off
setlocal
cd /d "%~dp0"
call "%~dp0tools\run_python.cmd" encoder_recovery_console.py --port COM3
pause
