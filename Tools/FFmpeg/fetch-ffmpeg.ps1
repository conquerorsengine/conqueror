# Downloads ffmpeg + ffprobe for the Recorder (249) (Windows): not put in the repository (large and GPL; the engine runs it as a separate program
# through a pipe). The default target is %APPDATA%\ConquerorEngine\ffmpeg where the Recorder looks; for a release package Tools\ffmpeg next to the editor:
#
#   powershell -ExecutionPolicy Bypass -File Tools\FFmpeg\fetch-ffmpeg.ps1 [target folder]
#
# Source: the gyan.dev "release essentials" build, verified with the published SHA-256.
param([string]$Dest = (Join-Path $env:APPDATA "ConquerorEngine\ffmpeg"))
$ErrorActionPreference = "Stop"
$base = "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip"
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("cq-ffmpeg-" + [guid]::NewGuid())
New-Item -ItemType Directory -Force -Path $tmp, $Dest | Out-Null
try {
    $zip = Join-Path $tmp "ffmpeg.zip"
    Invoke-WebRequest -UseBasicParsing -Uri $base -OutFile $zip
    $want = ((Invoke-WebRequest -UseBasicParsing -Uri "$base.sha256").Content.Trim() -split '\s+')[0].ToLower()
    $got = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower()
    if ($want -ne $got) { throw "Checksum mismatch ($got, expected $want): download not used." }
    Expand-Archive -Force -Path $zip -DestinationPath $tmp
    $bin = Get-ChildItem -Path $tmp -Recurse -Filter ffmpeg.exe | Select-Object -First 1
    Copy-Item -Force (Join-Path $bin.DirectoryName "ffmpeg.exe"), (Join-Path $bin.DirectoryName "ffprobe.exe") $Dest
    $license = Get-ChildItem -Path $tmp -Recurse -Filter LICENSE | Select-Object -First 1
    if ($license) { Copy-Item -Force $license.FullName (Join-Path $Dest "LICENSE.txt") }
    Write-Host "ffmpeg is in $Dest"
} finally {
    Remove-Item -Recurse -Force $tmp
}
