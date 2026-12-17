# win_startup_probe.ps1 <output folder> [seconds]: watches a Windows start of the editor (CI): a screenshot every second (what the user sees: the card, a white window ...) and every
# program the editor / the Launcher starts that opens a console window (cmd, conhost, where, dotnet, java, compilers ...): the list goes to <output>/spawned.txt
param([string]$Out, [int]$Seconds = 240, [switch]$NoShots, [string]$StopFile = '', [string]$NameRegex = '')
# -NoShots: no screenshots, only the spawned list (release check); -StopFile: the watcher ends as soon as this file exists; -NameRegex: regex of program names to report
New-Item -ItemType Directory -Force $Out | Out-Null
if (-not $NoShots) { Add-Type -AssemblyName System.Windows.Forms, System.Drawing }
$sw = [Diagnostics.Stopwatch]::StartNew()
$seen = @{}
$shot = 0
$names = if ($NameRegex) { $NameRegex } else { '^(cmd|conhost|where|powershell|pwsh|dotnet|java|javac|rustc|cargo|zig|cl|clang|clang\+\+|clang-cl|g\+\+|gcc|git|python|nvidia-smi)\.exe$' }
while ($sw.Elapsed.TotalSeconds -lt $Seconds -and -not ($StopFile -and (Test-Path $StopFile))) {
    $procs = Get-CimInstance Win32_Process | Select-Object ProcessId, ParentProcessId, Name
    $byId = @{}
    foreach ($p in $procs) { $byId[[int]$p.ProcessId] = $p }
    foreach ($p in $procs) {
        if ($p.Name -match $names -and -not $seen[[int]$p.ProcessId]) {
            $par = $byId[[int]$p.ParentProcessId]
            $gp = if ($par) { $byId[[int]$par.ParentProcessId] } else { $null }
            $own = ($par -and $par.Name -match '^(conquerorsengine|conquerorslauncher)\.exe$') -or ($gp -and $gp.Name -match '^(conquerorsengine|conquerorslauncher)\.exe$')
            if ($own) {
                $seen[[int]$p.ProcessId] = 1
                "SPAWNED $($p.Name) pid $($p.ProcessId) (parent $($par.Name)) at $([math]::Round($sw.Elapsed.TotalSeconds, 1)) s" | Add-Content "$Out/spawned.txt"
            }
        }
    }
    if (-not $NoShots -and $sw.Elapsed.TotalSeconds -ge $shot) {
        try {
            $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
            $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
            $g = [System.Drawing.Graphics]::FromImage($bmp)
            $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
            $bmp.Save("$Out/shot_{0:D3}.png" -f $shot, [System.Drawing.Imaging.ImageFormat]::Png)
            $g.Dispose(); $bmp.Dispose()
        } catch { }
        $shot++
    }
    Start-Sleep -Milliseconds 200
}
