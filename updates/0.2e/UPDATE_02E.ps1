$ErrorActionPreference = 'Stop'
$source = 'C:\Dev\CrashBashHD'
$game = 'C:\Dev\CrashBashGame'
$gfx = Join-Path $source 'port\platform\gfx.c'
$header = Join-Path $source 'port\platform\hd_preview.h'
$prims = Join-Path $source 'port\game\main\prims.c'
$exe = Join-Path $source 'build\port\windows-clang\crashbash.exe'
$gameExe = Join-Path $game 'crashbash.exe'
$marker = 'CRASHBASH_HD_02E_CHARACTER'
$backup = Join-Path $source 'hd-backup-02d'
$log = Join-Path $PSScriptRoot 'UPDATE-02E.log'
$utf8 = New-Object System.Text.UTF8Encoding($false)
Start-Transcript -Path $log -Force
try {
    if (Get-Process crashbash -ErrorAction SilentlyContinue) { throw 'Close Crash Bash first.' }
    foreach ($p in @($gfx,$header,$prims,$gameExe,(Join-Path $game 'Crash_HD_static.glb'),'C:\Dev\zlib\bin\libzlib.dll')) {
        if (!(Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing file: $p" }
    }
    $g = [IO.File]::ReadAllText($gfx)
    $p = [IO.File]::ReadAllText($prims)
    $hdr = [IO.File]::ReadAllText($header)
    $anchor = 'draw_object_model(n, (u8 *)colors, arg0->flags | arg2, arg0);'
    $replacement = @'
if (!((GameMode >= 0 && GameMode <= 3) && !(arg0->flags & 0x10000000) &&
                      ((n & 0x7000) == 0x1000 || (n & 0x7000) == 0x4000) &&
                      model == arg0->u6C.dbase &&
                      (model == &HeroModelBank[DB_CharsCrateCrash] || model == &HeroModelBank[DB_CharsCrate2Crash]) &&
                      gfx_hd_character(RenderState.layer, RenderState.otzAdd, RenderState.otLen))) {
                    draw_object_model(n, (u8 *)colors, arg0->flags | arg2, arg0);
                }
'@
    $decl = 'int gfx_hd_character(int layer, int otz_add, int ot_len);'
    if (!$g.Contains('#include "hd_preview.h"') -or !$g.Contains('hd_preview_draw();')) { throw 'Missing 0.2c/d hook.' }
    if (!$hdr.Contains('CRASHBASH_HD_02D_FIX1_TEXTURES') -and !$hdr.Contains($marker)) { throw 'Expected 0.2d FIX1 header.' }
    if (!$p.Contains($decl)) {
        if ([regex]::Matches($p,[regex]::Escape($anchor)).Count -ne 1) { throw 'Unexpected prims.c; no files changed.' }
        $p = $decl + "`n" + $p.Replace($anchor,$replacement)
    } elseif (!$p.Contains('gfx_hd_character(RenderState.layer, RenderState.otzAdd, RenderState.otLen)')) { throw 'Partial 0.2e hook detected.' }
    if (!$g.Contains('#include "maths.h"')) { $g = $g.Replace('#include "gfx.h"', '#include "gfx.h"' + "`n" + '#include "maths.h"') }
    if (!(Test-Path -LiteralPath $backup)) {
        if ($hdr.Contains($marker)) { throw 'Cannot create original backup from an already patched header.' }
        New-Item -ItemType Directory -Path $backup | Out-Null
        Copy-Item -LiteralPath $gfx -Destination (Join-Path $backup 'gfx.c')
        Copy-Item -LiteralPath $prims -Destination (Join-Path $backup 'prims.c')
        Copy-Item -LiteralPath $header -Destination (Join-Path $backup 'hd_preview.h')
        Copy-Item -LiteralPath $gameExe -Destination (Join-Path $backup 'crashbash.exe')
    }
    foreach ($f in @('gfx.c','prims.c','hd_preview.h','crashbash.exe')) { if (!(Test-Path (Join-Path $backup $f))) { throw 'Backup incomplete.' } }
    [IO.File]::WriteAllText($gfx,$g,$utf8)
    [IO.File]::WriteAllText($prims,$p,$utf8)
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'hd_preview_02e.h') -Destination $header -Force
    (Get-Item $gfx).LastWriteTime = Get-Date
    (Get-Item $prims).LastWriteTime = Get-Date
    (Get-Item $header).LastWriteTime = Get-Date
    $env:ZLIB_ROOT = 'C:\Dev\zlib'
    $env:PATH = "$env:ZLIB_ROOT\bin;$env:PATH"
    Push-Location (Join-Path $source 'port')
    try {
        Write-Host '[1/4] Configure'
        & cmake --preset windows-clang -DBASH_FETCH_SDL3=ON
        if ($LASTEXITCODE -ne 0) { throw 'Configure failed.' }
        Write-Host '[2/4] Compile'
        & cmake --build --preset windows-clang
        if ($LASTEXITCODE -ne 0) { throw 'Compile failed.' }
        $bytes = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($exe))
        if (!$bytes.Contains($marker) -or !$bytes.Contains('HD character: in-world Crash submitted')) { throw 'New renderer markers missing.' }
        Write-Host '[3/4] Test'
        & ctest --preset windows-clang
        if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
    } finally { Pop-Location }
    Write-Host '[4/4] Install verified executable'
    Copy-Item 'C:\Dev\zlib\bin\libzlib.dll' -Destination $game -Force
    Copy-Item -LiteralPath $exe -Destination $gameExe -Force
    if ((Get-FileHash $exe).Hash -ne (Get-FileHash $gameExe).Hash) { throw 'Installed EXE hash differs.' }
    foreach ($f in @('START_HD_CHARACTER.cmd','START_CLASSIC.cmd')) { Copy-Item -LiteralPath (Join-Path $PSScriptRoot $f) -Destination $game -Force }
    Write-Host 'SUCCESS: 0.2e verified and installed.' -ForegroundColor Green
} catch { Write-Host $_ -ForegroundColor Red; exit 1 } finally { Stop-Transcript }
Push-Location $game
try { $env:CRASHBASH_HD_PREVIEW = ''; $env:CRASHBASH_HD_CHARACTER = Join-Path $game 'Crash_HD_static.glb'; & $gameExe } finally { Pop-Location }
