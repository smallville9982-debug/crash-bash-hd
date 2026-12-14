$ErrorActionPreference = 'Stop'
$source = 'C:\Dev\CrashBashHD'
$game = 'C:\Dev\CrashBashGame'
$gfx = Join-Path $source 'port\platform\gfx.c'
$header = Join-Path $source 'port\platform\hd_preview.h'
$exe = Join-Path $source 'build\port\windows-clang\crashbash.exe'
$gameExe = Join-Path $game 'crashbash.exe'
$marker = 'CRASHBASH_HD_02D_FIX1_TEXTURES'
$log = Join-Path $PSScriptRoot 'UPDATE-02D-FIX1.log'
Start-Transcript -Path $log -Force
try {
    if (Get-Process crashbash -ErrorAction SilentlyContinue) { throw 'Close Crash Bash first.' }
    foreach ($p in @($gfx,$header,$gameExe,(Join-Path $game 'Crash_HD_static.glb'),'C:\Dev\zlib\bin\libzlib.dll')) {
        if (!(Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing file: $p" }
    }
    if (!([IO.File]::ReadAllText($gfx).Contains('#include "hd_preview.h"')) -or !([IO.File]::ReadAllText($gfx).Contains('hd_preview_draw();'))) { throw '0.2c preview hook missing.' }
    if (!(Test-Path "$header.02c-backup")) { Copy-Item -LiteralPath $header -Destination "$header.02c-backup" }
    if (!(Test-Path (Join-Path $game 'crashbash.02c-backup.exe'))) { Copy-Item -LiteralPath $gameExe -Destination (Join-Path $game 'crashbash.02c-backup.exe') }
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'hd_preview_02d.h') -Destination $header -Force
    # Force Ninja to rebuild gfx.c, even if the archived header has an older timestamp.
    (Get-Item -LiteralPath $header).LastWriteTime = Get-Date
    (Get-Item -LiteralPath $gfx).LastWriteTime = Get-Date
    $env:ZLIB_ROOT = 'C:\Dev\zlib'
    $env:PATH = "$env:ZLIB_ROOT\bin;$env:PATH"
    Write-Host '[1/4] Configure and rebuild renderer'
    Push-Location (Join-Path $source 'port')
    try {
        & cmake --preset windows-clang -DBASH_FETCH_SDL3=ON
        if ($LASTEXITCODE -ne 0) { throw 'Configure failed.' }
        & cmake --build --preset windows-clang
        if ($LASTEXITCODE -ne 0) { throw 'Compile failed.' }
        Write-Host '[2/4] Verify executable version marker'
        if (!(Test-Path -LiteralPath $exe)) { throw 'Compiled EXE missing.' }
        if (!([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($exe)).Contains($marker))) { throw 'New version marker missing in compiled EXE. Game not updated.' }
        Write-Host '[3/4] Run tests'
        & ctest --preset windows-clang
        if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
    } finally { Pop-Location }
    Write-Host '[4/4] Install verified executable'
    Copy-Item -LiteralPath 'C:\Dev\zlib\bin\libzlib.dll' -Destination $game -Force
    Copy-Item -LiteralPath $exe -Destination $gameExe -Force
    if ((Get-FileHash -LiteralPath $exe).Hash -ne (Get-FileHash -LiteralPath $gameExe).Hash) { throw 'Installed EXE hash differs.' }
    Write-Host 'SUCCESS: 0.2d FIX1 verified and installed.' -ForegroundColor Green
} catch {
    Write-Host $_ -ForegroundColor Red
    exit 1
} finally { Stop-Transcript }
Push-Location $game
try { $env:CRASHBASH_HD_PREVIEW = Join-Path $game 'Crash_HD_static.glb'; & $gameExe } finally { Pop-Location }
