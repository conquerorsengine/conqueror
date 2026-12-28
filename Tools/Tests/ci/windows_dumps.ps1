# Windows writes a minidump of every program that crashes, also when the crash never reaches the engine's own report (a fault in a thread of the
# graphics driver, a stack that cannot be unwound). regression.py opens them with the debugger (CQ_SYSTEM_DUMPS)
$folder = 'C:\cqdumps'
New-Item -ItemType Directory -Force $folder | Out-Null
$key = 'HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps'
New-Item -Force $key | Out-Null
Set-ItemProperty $key DumpFolder $folder
Set-ItemProperty $key DumpType 1 -Type DWord
Set-ItemProperty $key DumpCount 20 -Type DWord
if ($env:GITHUB_ENV) { "CQ_SYSTEM_DUMPS=C:/cqdumps" | Out-File -Append -Encoding utf8 $env:GITHUB_ENV }
