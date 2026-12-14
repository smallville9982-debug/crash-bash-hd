@echo off
setlocal
cd /d "%~dp0"
set "CRASHBASH_HD_PREVIEW="
set "CRASHBASH_HD_CHARACTER=%~dp0Crash_HD_static.glb"
set "CRASHBASH_HD_HEIGHT=600"
set "CRASHBASH_HD_LIGHT=168"
set "CRASHBASH_HD_YAW=0"
crashbash.exe
