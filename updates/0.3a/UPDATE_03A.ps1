$ErrorActionPreference='Stop'
$s='C:\Dev\CrashBashHD'; $g='C:\Dev\CrashBashGame'
$h=Join-Path $s 'port\platform\hd_preview.h'; $gfx=Join-Path $s 'port\platform\gfx.c'
$exe=Join-Path $s 'build\port\windows-clang\crashbash.exe'; $dest=Join-Path $g 'crashbash.exe'
$b=Join-Path $s 'hd-backup-02f'; $marker='CRASHBASH_HD_03A_SKELETAL'; $prev='CRASHBASH_HD_02F_CHARACTER'
$launcher=Join-Path $g 'START_HD_CHARACTER.cmd'; $rig=Join-Path $PSScriptRoot 'Crash_HD_rig.glb'; $rigDest=Join-Path $g 'Crash_HD_rig.glb'
$expectedRig='EBD3DEABD885FC45C9C339DC28C038129E593C41928C31FF488487871FD03725'
$backupReady=$false; $changed=$false
Start-Transcript -Path (Join-Path $PSScriptRoot 'UPDATE-03A.log') -Force
try {
 if(Get-Process crashbash -ErrorAction SilentlyContinue){throw 'Close Crash Bash first.'}
 foreach($p in @($h,$gfx,$dest,$launcher,(Join-Path $g 'Crash_HD_static.glb'),$rig,(Join-Path $PSScriptRoot 'hd_preview_03a.h'),'C:\Dev\zlib\bin\libzlib.dll')){
  if(!(Test-Path -LiteralPath $p -PathType Leaf)){throw "Missing: $p"}
 }
 if((Get-FileHash -LiteralPath $rig -Algorithm SHA256).Hash -ne $expectedRig){throw 'Rig checksum mismatch. Extract the archive again.'}
 $old=[IO.File]::ReadAllText($h)
 if(!$old.Contains($prev) -and !$old.Contains($marker)){throw 'Expected 0.2f renderer.'}
 $oldLauncher=[IO.File]::ReadAllText($launcher)
 if($oldLauncher.Contains('Crash_HD_static.glb')){$newLauncher=$oldLauncher.Replace('Crash_HD_static.glb','Crash_HD_rig.glb')}
 elseif($oldLauncher.Contains('Crash_HD_rig.glb')){$newLauncher=$oldLauncher}
 else{throw 'Expected Crash_HD_static.glb in START_HD_CHARACTER.cmd. Custom launcher not changed.'}
 if(!(Test-Path -LiteralPath $b)){
  if(!$old.Contains($prev)){throw 'Cannot back up an already updated renderer.'}
  if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dest)).Contains($prev)){throw 'Installed EXE is not the expected 0.2f.'}
  New-Item -ItemType Directory -Path $b | Out-Null
  Copy-Item -LiteralPath $h -Destination "$b\hd_preview.h"
  Copy-Item -LiteralPath $dest -Destination "$b\crashbash.exe"
  Copy-Item -LiteralPath $launcher -Destination "$b\START_HD_CHARACTER.cmd"
 }
 foreach($f in @('hd_preview.h','crashbash.exe','START_HD_CHARACTER.cmd')){if(!(Test-Path -LiteralPath "$b\$f" -PathType Leaf)){throw 'Backup incomplete.'}}
 $backupReady=$true
 Write-Host '0.2f backup ready. Preserving existing height, light and yaw settings.'
 $changed=$true
 Copy-Item -LiteralPath "$PSScriptRoot\hd_preview_03a.h" -Destination $h -Force
 (Get-Item -LiteralPath $h).LastWriteTime=Get-Date; (Get-Item -LiteralPath $gfx).LastWriteTime=Get-Date
 $env:ZLIB_ROOT='C:\Dev\zlib'; $env:PATH="$env:ZLIB_ROOT\bin;$env:PATH"
 Push-Location "$s\port"
 try {
  & cmake --preset windows-clang -DBASH_FETCH_SDL3=ON; if($LASTEXITCODE -ne 0){throw 'Configure failed.'}
  & cmake --build --preset windows-clang; if($LASTEXITCODE -ne 0){throw 'Build failed.'}
  if(!(Test-Path -LiteralPath $exe -PathType Leaf)){throw 'New EXE missing.'}
  if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($exe)).Contains($marker)){throw 'New build marker missing.'}
  & ctest --preset windows-clang; if($LASTEXITCODE -ne 0){throw 'Tests failed.'}
 } finally {Pop-Location}
 Copy-Item -LiteralPath $rig -Destination $rigDest -Force
 if((Get-FileHash -LiteralPath $rigDest -Algorithm SHA256).Hash -ne $expectedRig){throw 'Copied rig checksum differs.'}
 Copy-Item -LiteralPath 'C:\Dev\zlib\bin\libzlib.dll' -Destination $g -Force
 Copy-Item -LiteralPath $exe -Destination $dest -Force
 if((Get-FileHash -LiteralPath $exe).Hash -ne (Get-FileHash -LiteralPath $dest).Hash){throw 'EXE hash differs.'}
 [IO.File]::WriteAllText($launcher,$newLauncher,[Text.UTF8Encoding]::new($false))
 Copy-Item -LiteralPath "$PSScriptRoot\START_HD_BINDPOSE.cmd" -Destination $g -Force
 Write-Host 'SUCCESS: 0.3a skeletal test verified and installed.' -ForegroundColor Green
} catch {
 Write-Host $_ -ForegroundColor Red
 if($changed -and $backupReady){
  try {
   Copy-Item -LiteralPath "$b\hd_preview.h" -Destination $h -Force
   (Get-Item -LiteralPath $h).LastWriteTime=Get-Date; (Get-Item -LiteralPath $gfx).LastWriteTime=Get-Date
   Copy-Item -LiteralPath "$b\crashbash.exe" -Destination $dest -Force
   Copy-Item -LiteralPath "$b\START_HD_CHARACTER.cmd" -Destination $launcher -Force
   Write-Host 'Previous 0.2f files restored.' -ForegroundColor Yellow
  } catch {Write-Host "Automatic restore failed: $_. Run RESTORE_02F.cmd." -ForegroundColor Red}
 }
 exit 1
} finally {Stop-Transcript}
& $launcher
