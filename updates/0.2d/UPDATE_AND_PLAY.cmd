@echo off
setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0UPDATE_FIX1.ps1"
if errorlevel 1 echo Update failed. Send UPDATE-02D-FIX1.log.
pause
