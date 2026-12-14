@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0UPDATE_02E.ps1"
if errorlevel 1 echo Update failed. Send UPDATE-02E.log.
pause
