@echo off
setlocal
cd /d "%~dp0"
if not exist "Crash_HD_static.glb" (echo Missing Crash_HD_static.glb & pause & exit /b 1)
if not exist "crashbash.exe" (echo Missing crashbash.exe & pause & exit /b 1)
set "PATH=C:\Dev\zlib\bin;%PATH%"
set "CRASHBASH_HD_PREVIEW=%~dp0Crash_HD_static.glb"
crashbash.exe
pause
