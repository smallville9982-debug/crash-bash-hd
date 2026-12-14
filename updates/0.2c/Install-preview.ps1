param([string]$Source = 'C:\Dev\CrashBashHD')
$ErrorActionPreference = 'Stop'
$gfx = Join-Path $Source 'port\platform\gfx.c'
$header = Join-Path $Source 'port\platform\hd_preview.h'
if (!(Test-Path -LiteralPath $gfx)) { throw "Not found: $gfx" }
$s = [IO.File]::ReadAllText($gfx)
$anchor = 'void gfx_end_frame(void) {'
$hook = '#include "hd_preview.h"' + "`n`n" + $anchor
if (!$s.Contains('#define MAX_TRIS 500000')) { throw 'Expected 0.2a renderer (MAX_TRIS 500000).' }
if (!$s.Contains('#include "hd_preview.h"')) {
    if ([regex]::Matches($s,[regex]::Escape($anchor)).Count -ne 1) { throw 'Unexpected renderer source; no changes made.' }
    if (Test-Path -LiteralPath "$gfx.pre-hd-preview") { throw 'Backup already exists; inspect before retrying.' }
    Copy-Item -LiteralPath $gfx -Destination "$gfx.pre-hd-preview"
    $s = $s.Replace($anchor, $hook + "`n    hd_preview_draw();")
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'hd_preview.h') -Destination $header -Force
    [IO.File]::WriteAllText($gfx,$s,(New-Object System.Text.UTF8Encoding($false)))
} else {
    if (!$s.Contains('hd_preview_draw();')) { throw 'Partial patch detected; inspect source.' }
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'hd_preview.h') -Destination $header -Force
}
Write-Host 'HD preview hook installed. Original gfx.c backed up.'
