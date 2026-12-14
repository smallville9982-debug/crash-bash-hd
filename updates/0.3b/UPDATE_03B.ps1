$ErrorActionPreference='Stop'
$s='C:\Dev\CrashBashHD'; $g='C:\Dev\CrashBashGame'
$h="$s\port\platform\hd_preview.h"; $gfx="$s\port\platform\gfx.c"; $prims="$s\port\game\main\prims.c"
$exe="$s\build\port\windows-clang\crashbash.exe"; $dest="$g\crashbash.exe"; $b="$s\hd-backup-03a"
$marker='CRASHBASH_HD_03B_LOCOMOTION'; $prev='CRASHBASH_HD_03A_SKELETAL'; $launcher="$g\START_HD_CHARACTER.cmd"
$changed=$false
Start-Transcript -Path "$PSScriptRoot\UPDATE-03B.log" -Force
try {
 if(Get-Process crashbash -ErrorAction SilentlyContinue){throw 'Close Crash Bash first.'}
 foreach($p in @($h,$gfx,$prims,$dest,$launcher,"$g\Crash_HD_rig.glb","$PSScriptRoot\hd_preview_03b.h",'C:\Dev\zlib\bin\libzlib.dll')){if(!(Test-Path -LiteralPath $p -PathType Leaf)){throw "Missing: $p"}}
 $old=[IO.File]::ReadAllText($h); $p=[IO.File]::ReadAllText($prims)
 if(!$old.Contains($prev)){throw 'Expected working 0.3a FIX1. Restore it first if already updated.'}
 if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($dest)).Contains($prev)){throw 'Installed EXE is not 0.3a.'}
 $decl='int gfx_hd_character(int layer, int otz_add, int ot_len);'
 $call='gfx_hd_character(RenderState.layer, RenderState.otzAdd, RenderState.otLen)'
 if([regex]::Matches($p,[regex]::Escape($decl)).Count -ne 1 -or [regex]::Matches($p,[regex]::Escape($call)).Count -ne 1){throw 'Unexpected renderer hook.'}
 $p=$p.Replace($decl,'int gfx_hd_character(int layer, int otz_add, int ot_len, int player, int speed);')
 $helper=@'
/* HD renderer only: read the owning hero's original movement speed. */
static int hd_hero_locomotion(subengine *obj, int layer, int otz_add, int ot_len) {
    for (int i=0;i<4;i++) {
        if (Heroes[i].hero_sub==obj && Heroes[i].hero_move) {
            return gfx_hd_character(layer,otz_add,ot_len,i,Heroes[i].hero_move->forward_speed);
        }
    }
    return gfx_hd_character(layer,otz_add,ot_len,-1,0);
}

'@
 $anchor='void draw_object(subengine *arg0, MATRIX *arg1, s32 arg2) {'
 if([regex]::Matches($p,[regex]::Escape($anchor)).Count -ne 1){throw 'Unexpected draw_object.'}
 $p=$p.Replace($anchor,$helper+"`n"+$anchor).Replace($call,'hd_hero_locomotion(arg0, RenderState.layer, RenderState.otzAdd, RenderState.otLen)')
 if(!(Test-Path -LiteralPath $b)){
  New-Item -ItemType Directory -Path $b | Out-Null
  Copy-Item -LiteralPath $h -Destination "$b\hd_preview.h"
  Copy-Item -LiteralPath $prims -Destination "$b\prims.c"
  Copy-Item -LiteralPath $dest -Destination "$b\crashbash.exe"
 }
 foreach($f in @('hd_preview.h','prims.c','crashbash.exe')){if(!(Test-Path -LiteralPath "$b\$f" -PathType Leaf)){throw 'Backup incomplete.'}}
 $changed=$true
 Copy-Item -LiteralPath "$PSScriptRoot\hd_preview_03b.h" -Destination $h -Force
 [IO.File]::WriteAllText($prims,$p,[Text.UTF8Encoding]::new($false))
 (Get-Item -LiteralPath $h).LastWriteTime=Get-Date; (Get-Item -LiteralPath $gfx).LastWriteTime=Get-Date; (Get-Item -LiteralPath $prims).LastWriteTime=Get-Date
 $env:ZLIB_ROOT='C:\Dev\zlib'; $env:PATH="$env:ZLIB_ROOT\bin;$env:PATH"
 Push-Location "$s\port"
 try {
  & cmake --preset windows-clang -DBASH_FETCH_SDL3=ON; if($LASTEXITCODE -ne 0){throw 'Configure failed.'}
  & cmake --build --preset windows-clang; if($LASTEXITCODE -ne 0){throw 'Build failed.'}
  if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($exe)).Contains($marker)){throw 'New build marker missing.'}
  & ctest --preset windows-clang; if($LASTEXITCODE -ne 0){throw 'Tests failed.'}
 } finally {Pop-Location}
 Copy-Item -LiteralPath $exe -Destination $dest -Force
 if((Get-FileHash -LiteralPath $exe).Hash -ne (Get-FileHash -LiteralPath $dest).Hash){throw 'EXE hash differs.'}
 Write-Host 'SUCCESS: 0.3b idle/run installed. Launcher and rig unchanged.' -ForegroundColor Green
} catch {
 Write-Host $_ -ForegroundColor Red
 if($changed){try {
  Copy-Item -LiteralPath "$b\hd_preview.h" -Destination $h -Force
  Copy-Item -LiteralPath "$b\prims.c" -Destination $prims -Force
  (Get-Item -LiteralPath $gfx).LastWriteTime=Get-Date
  Copy-Item -LiteralPath "$b\crashbash.exe" -Destination $dest -Force
  Write-Host 'Previous 0.3a restored.' -ForegroundColor Yellow
 } catch {Write-Host "Restore failed: $_. Run RESTORE_03A.cmd." -ForegroundColor Red}}
 exit 1
} finally {Stop-Transcript}
& $launcher
