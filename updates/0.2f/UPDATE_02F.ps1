$ErrorActionPreference='Stop'
$s='C:\Dev\CrashBashHD'; $g='C:\Dev\CrashBashGame'
$h=Join-Path $s 'port\platform\hd_preview.h'; $gfx=Join-Path $s 'port\platform\gfx.c'
$exe=Join-Path $s 'build\port\windows-clang\crashbash.exe'; $dest=Join-Path $g 'crashbash.exe'
$b=Join-Path $s 'hd-backup-02e'; $marker='CRASHBASH_HD_02F_CHARACTER'
Start-Transcript -Path (Join-Path $PSScriptRoot 'UPDATE-02F.log') -Force
try {
 if(Get-Process crashbash -ErrorAction SilentlyContinue){throw 'Close Crash Bash first.'}
 foreach($p in @($h,$gfx,$dest,(Join-Path $g 'Crash_HD_static.glb'),(Join-Path $g 'START_HD_CHARACTER.cmd'),'C:\Dev\zlib\bin\libzlib.dll')){if(!(Test-Path -LiteralPath $p -PathType Leaf)){throw "Missing: $p"}}
 $old=[IO.File]::ReadAllText($h)
 if(!$old.Contains('CRASHBASH_HD_02E_CHARACTER') -and !$old.Contains($marker)){throw 'Expected 0.2e header.'}
 if(!(Test-Path $b)){
  if(!$old.Contains('CRASHBASH_HD_02E_CHARACTER')){throw 'Cannot back up already updated header.'}
  New-Item -ItemType Directory -Path $b | Out-Null
  Copy-Item $h "$b\hd_preview.h"
  Copy-Item $dest "$b\crashbash.exe"
  Copy-Item "$g\START_HD_CHARACTER.cmd" "$b\START_HD_CHARACTER.cmd"
 }
 foreach($f in @('hd_preview.h','crashbash.exe','START_HD_CHARACTER.cmd')){if(!(Test-Path "$b\$f")){throw 'Backup incomplete.'}}
 Copy-Item "$PSScriptRoot\hd_preview_02f.h" $h -Force
 (Get-Item $h).LastWriteTime=Get-Date; (Get-Item $gfx).LastWriteTime=Get-Date
 $env:ZLIB_ROOT='C:\Dev\zlib'; $env:PATH="$env:ZLIB_ROOT\bin;$env:PATH"
 Push-Location "$s\port"
 try {
  & cmake --preset windows-clang -DBASH_FETCH_SDL3=ON; if($LASTEXITCODE -ne 0){throw 'Configure failed.'}
  & cmake --build --preset windows-clang; if($LASTEXITCODE -ne 0){throw 'Build failed.'}
  if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($exe)).Contains($marker)){throw 'New build marker missing.'}
  & ctest --preset windows-clang; if($LASTEXITCODE -ne 0){throw 'Tests failed.'}
 } finally {Pop-Location}
 Copy-Item 'C:\Dev\zlib\bin\libzlib.dll' $g -Force
 Copy-Item $exe $dest -Force
 if((Get-FileHash $exe).Hash -ne (Get-FileHash $dest).Hash){throw 'EXE hash differs.'}
 Copy-Item "$PSScriptRoot\START_HD_CHARACTER.cmd" $g -Force
 Write-Host 'SUCCESS: 0.2f installed.' -ForegroundColor Green
} catch {Write-Host $_ -ForegroundColor Red; exit 1} finally {Stop-Transcript}
& "$g\START_HD_CHARACTER.cmd"
