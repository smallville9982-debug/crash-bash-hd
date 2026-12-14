@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0UPDATE_03B.ps1"
if errorlevel 1 echo Update failed. Send UPDATE-03B.log.
pause
