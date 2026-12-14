$ErrorActionPreference='Stop'
if (Get-Process crashbash -ErrorAction SilentlyContinue) { throw 'Close game first.' }
$s='C:\Dev\CrashBashHD'; $b=Join-Path $s 'hd-backup-02d'; $g='C:\Dev\CrashBashGame'
foreach($f in @('gfx.c','prims.c','hd_preview.h','crashbash.exe')) {if(!(Test-Path (Join-Path $b $f))){throw "Missing backup $f"}}
Copy-Item "$b\gfx.c" "$s\port\platform\gfx.c" -Force
Copy-Item "$b\prims.c" "$s\port\game\main\prims.c" -Force
Copy-Item "$b\hd_preview.h" "$s\port\platform\hd_preview.h" -Force
Copy-Item "$b\crashbash.exe" "$g\crashbash.exe" -Force
foreach($p in @("$s\port\platform\gfx.c","$s\port\game\main\prims.c","$s\port\platform\hd_preview.h")){(Get-Item $p).LastWriteTime=Get-Date}
Write-Host '0.2d restored. Use START_HD_PREVIEW.cmd for the old preview.'
