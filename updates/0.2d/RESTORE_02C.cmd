@echo off
setlocal
if not exist "C:\Dev\CrashBashGame\crashbash.02c-backup.exe" (echo Backup not found & pause & exit /b 1)
copy /y "C:\Dev\CrashBashGame\crashbash.02c-backup.exe" "C:\Dev\CrashBashGame\crashbash.exe" || exit /b 1
copy /y "C:\Dev\CrashBashHD\port\platform\hd_preview.h.02c-backup" "C:\Dev\CrashBashHD\port\platform\hd_preview.h" || exit /b 1
echo 0.2c restored.
pause
