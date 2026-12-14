@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0UPDATE_02F.ps1"
if errorlevel 1 echo Update failed. Send UPDATE-02F.log.
pause
