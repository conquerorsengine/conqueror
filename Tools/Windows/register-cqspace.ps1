# Makes .cqspace files open with the Conqueror Player (264): only for this user (HKCU, no administrator rights needed).
# usage: powershell -ExecutionPolicy Bypass -File Tools\Windows\register-cqspace.ps1 <the conquerorsruntime.exe folder>
param([Parameter(Mandatory = $true)][string]$Bin)
# 395: the new name is conquerorsruntime.exe; ConquerorRuntime.exe in old versions
$exe = Join-Path (Resolve-Path $Bin) "conquerorsruntime.exe"
if (-not (Test-Path $exe)) { $exe = Join-Path (Resolve-Path $Bin) "ConquerorRuntime.exe" }
if (-not (Test-Path $exe)) { Write-Error "no conquerorsruntime.exe in $Bin"; exit 1 }
$classes = "HKCU:\Software\Classes"
New-Item -Path "$classes\.cqspace" -Force | Out-Null
Set-ItemProperty -Path "$classes\.cqspace" -Name "(Default)" -Value "ConquerorEngine.Game"
Set-ItemProperty -Path "$classes\.cqspace" -Name "Content Type" -Value "application/x-cqspace"
New-Item -Path "$classes\ConquerorEngine.Game\DefaultIcon" -Force | Out-Null
Set-ItemProperty -Path "$classes\ConquerorEngine.Game" -Name "(Default)" -Value "Conqueror game"
Set-ItemProperty -Path "$classes\ConquerorEngine.Game\DefaultIcon" -Name "(Default)" -Value "`"$exe`",0"
New-Item -Path "$classes\ConquerorEngine.Game\shell\open\command" -Force | Out-Null
Set-ItemProperty -Path "$classes\ConquerorEngine.Game\shell\open\command" -Name "(Default)" -Value "`"$exe`" `"%1`""
Write-Output ".cqspace files now open with $exe"
