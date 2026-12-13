@echo off
setlocal
if "%~1"=="" (echo Usage: build-local.cmd C:\Dev\CrashBashHD& exit /b 2)
if not exist "%~1\port\CMakePresets.json" (echo Invalid source directory& exit /b 2)
if not defined ZLIB_ROOT set "ZLIB_ROOT=C:\Dev\zlib"
set "PATH=%ZLIB_ROOT%\bin;%PATH%"
pushd "%~1\port" || exit /b 1
cmake --preset windows-clang -DBASH_FETCH_SDL3=ON
if errorlevel 1 goto failed
cmake --build --preset windows-clang
if errorlevel 1 goto failed
ctest --preset windows-clang
if errorlevel 1 goto failed
popd
echo Build and tests passed.
exit /b 0
:failed
popd
echo Build or tests failed.
exit /b 1
