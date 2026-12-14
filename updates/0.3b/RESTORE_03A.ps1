$ErrorActionPreference='Stop'
try {
 if(Get-Process crashbash -ErrorAction SilentlyContinue){throw 'Close game first.'}
 $s='C:\Dev\CrashBashHD'; $g='C:\Dev\CrashBashGame'; $b="$s\hd-backup-03a"
 foreach($f in @('hd_preview.h','prims.c','crashbash.exe')){if(!(Test-Path -LiteralPath "$b\$f" -PathType Leaf)){throw "Missing backup: $f"}}
 Copy-Item -LiteralPath "$b\hd_preview.h" -Destination "$s\port\platform\hd_preview.h" -Force
 Copy-Item -LiteralPath "$b\prims.c" -Destination "$s\port\game\main\prims.c" -Force
 (Get-Item -LiteralPath "$s\port\platform\gfx.c").LastWriteTime=Get-Date
 Copy-Item -LiteralPath "$b\crashbash.exe" -Destination "$g\crashbash.exe" -Force
 Write-Host '0.3a restored.' -ForegroundColor Green
} catch {Write-Host $_ -ForegroundColor Red; exit 1}
