@echo off
setlocal
cd /d "%~dp0"
call "%~dp0tools\run_python.cmd" v12_parameter_recorder.py --port COM3 --seconds 60
pause
