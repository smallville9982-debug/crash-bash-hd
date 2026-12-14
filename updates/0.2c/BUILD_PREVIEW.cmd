@echo off
setlocal
set "SOURCE=C:\Dev\CrashBashHD"
if not "%~1"=="" set "SOURCE=%~1"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install-preview.ps1" -Source "%SOURCE%"
if errorlevel 1 goto failed
set "ZLIB_ROOT=C:\Dev\zlib"
set "PATH=%ZLIB_ROOT%\bin;%PATH%"
pushd "%SOURCE%\port" || goto failed
cmake --preset windows-clang -DBASH_FETCH_SDL3=ON
if errorlevel 1 goto failedpop
cmake --build --preset windows-clang
if errorlevel 1 goto failedpop
ctest --preset windows-clang
if errorlevel 1 goto failedpop
popd
echo Build and tests passed. Copy the new EXE into a separate test game folder.
pause
exit /b 0
:failedpop
popd
:failed
echo Build or patch failed. Capture the error above.
pause
exit /b 1
