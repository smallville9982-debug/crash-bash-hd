$ErrorActionPreference='Stop'
try {
 if(Get-Process crashbash -ErrorAction SilentlyContinue){throw 'Close game first.'}
 $s='C:\Dev\CrashBashHD'; $g='C:\Dev\CrashBashGame'; $b="$s\hd-backup-02f"
 foreach($f in @('hd_preview.h','crashbash.exe','START_HD_CHARACTER.cmd')){if(!(Test-Path -LiteralPath "$b\$f" -PathType Leaf)){throw "Missing backup: $f"}}
 Copy-Item -LiteralPath "$b\hd_preview.h" -Destination "$s\port\platform\hd_preview.h" -Force
 (Get-Item -LiteralPath "$s\port\platform\hd_preview.h").LastWriteTime=Get-Date
 (Get-Item -LiteralPath "$s\port\platform\gfx.c").LastWriteTime=Get-Date
 Copy-Item -LiteralPath "$b\crashbash.exe" -Destination "$g\crashbash.exe" -Force
 Copy-Item -LiteralPath "$b\START_HD_CHARACTER.cmd" -Destination "$g\START_HD_CHARACTER.cmd" -Force
 Write-Host '0.2f restored.' -ForegroundColor Green
} catch {Write-Host $_ -ForegroundColor Red; exit 1}
