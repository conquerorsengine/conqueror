# Windows Defender looks at our programs: a false alarm would remove them from the user's computer. usage: windows_virus_scan.ps1 <bin folder>
# On machines where the service does not run (GitHub's x64 Windows) it says so and does not fail
param([Parameter(Mandatory)][string]$Bin)
$PSNativeCommandUseErrorActionPreference = $false
$tool = Get-ChildItem "$env:ProgramData\Microsoft\Windows Defender\Platform\*\MpCmdRun.exe" -ErrorAction SilentlyContinue | Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
if (-not $tool) { $tool = "$env:ProgramFiles\Windows Defender\MpCmdRun.exe" }
if (-not (Test-Path $tool)) { "Windows Defender is not installed here"; exit 0 }
$bad = 0; $files = @(Get-ChildItem $Bin -File | Where-Object Extension -in ".exe", ".dll")
if ($files.Count -eq 0) { "no programs in $Bin"; exit 1 }
foreach ($file in $files) {
    $answer = (& $tool -Scan -ScanType 3 -File $file.FullName -DisableRemediation) -join "`n"
    if ($answer -match "found no threats") { "clean  $($file.Name)" }
    elseif ($answer -match "Failed") { "the scanner does not run here: $($answer -split "`n" | Select-Object -Last 2)"; exit 0 }
    else { "FOUND  $($file.Name)`n$answer"; $bad = 1 }
}
exit $bad
