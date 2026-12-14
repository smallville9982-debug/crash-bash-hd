$ErrorActionPreference='Stop'
if(Get-Process crashbash -ErrorAction SilentlyContinue){throw 'Close game first.'}
$s='C:\Dev\CrashBashHD'; $g='C:\Dev\CrashBashGame'; $b="$s\hd-backup-02e"
foreach($f in @('hd_preview.h','crashbash.exe','START_HD_CHARACTER.cmd')){if(!(Test-Path "$b\$f")){throw "Missing backup: $f"}}
Copy-Item "$b\hd_preview.h" "$s\port\platform\hd_preview.h" -Force
(Get-Item "$s\port\platform\hd_preview.h").LastWriteTime=Get-Date
Copy-Item "$b\crashbash.exe" "$g\crashbash.exe" -Force
Copy-Item "$b\START_HD_CHARACTER.cmd" "$g\START_HD_CHARACTER.cmd" -Force
Write-Host '0.2e restored.'
