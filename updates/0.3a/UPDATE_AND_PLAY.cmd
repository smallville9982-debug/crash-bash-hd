@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0UPDATE_03A.ps1"
if errorlevel 1 echo Update failed. Send UPDATE-03A.log.
pause
