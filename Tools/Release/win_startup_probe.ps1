# win_startup_probe.ps1 <output folder> [seconds]: watches a Windows start of the editor (CI): a screenshot every second (what the user sees: the card, a white window ...) and every
# program the editor / the Launcher starts that opens a console window (cmd, conhost, where, dotnet, java, compilers ...): the list goes to <output>/spawned.txt
param([string]$Out, [int]$Seconds = 240, [switch]$NoShots, [string]$StopFile = '', [string]$NameRegex = '')
# -NoShots: no screenshots, only the spawned list (release check); -StopFile: the watcher ends as soon as this file exists; -NameRegex: regex of program names to report
New-Item -ItemType Directory -Force $Out | Out-Null
# A console window the user would SEE: a visible top-level window of the console classes (classic conhost, Windows Terminal host). A program started with CREATE_NO_WINDOW
# (our hidden PopenHidden / RunShellHidden) shows nothing and must not count.
Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public class CqConsoleWindows {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    public static List<string> Visible() {
        var r = new List<string>();
        EnumWindows((h, l) => {
            if (IsWindowVisible(h)) {
                var sb = new StringBuilder(256);
                GetClassName(h, sb, 256);
                string c = sb.ToString();
                if (c == "ConsoleWindowClass" || c == "CASCADIA_HOSTING_WINDOW_CLASS") { uint pid; GetWindowThreadProcessId(h, out pid); r.Add(h.ToInt64().ToString() + ":" + c + ":" + pid.ToString()); }
            }
            return true;
        }, IntPtr.Zero);
        return r;
    }
}
"@
if (-not $NoShots) { Add-Type -AssemblyName System.Windows.Forms, System.Drawing }
$sw = [Diagnostics.Stopwatch]::StartNew()
$seen = @{}
$alive = @{}   # programs of ours that are still running (hidden or not)
$visibleSeen = $false
$logged = @{}
# The console windows that exist before we start (the CI runner's own console is always open): only a NEW one counts
$baseline = @{}
foreach ($w in [CqConsoleWindows]::Visible()) { $baseline[$w.Substring(0, $w.LastIndexOf(':'))] = 1 }
$shot = 0
$names = if ($NameRegex) { $NameRegex } else { '^(cmd|conhost|where|powershell|pwsh|dotnet|java|javac|rustc|cargo|zig|cl|clang|clang\+\+|clang-cl|g\+\+|gcc|git|python|nvidia-smi)\.exe$' }
while ($sw.Elapsed.TotalSeconds -lt $Seconds -and -not ($StopFile -and (Test-Path $StopFile))) {
    $procs = Get-CimInstance Win32_Process | Select-Object ProcessId, ParentProcessId, Name, CommandLine
    $byId = @{}
    foreach ($p in $procs) { $byId[[int]$p.ProcessId] = $p }
    foreach ($p in $procs) {
        if ($p.Name -match $names -and -not $seen[[int]$p.ProcessId]) {
            $par = $byId[[int]$p.ParentProcessId]
            $gp = if ($par) { $byId[[int]$par.ParentProcessId] } else { $null }
            $own = ($par -and $par.Name -match '^(conquerorsengine|conquerorslauncher)\.exe$') -or ($gp -and $gp.Name -match '^(conquerorsengine|conquerorslauncher)\.exe$')
            if ($own) {
                $seen[[int]$p.ProcessId] = 1
                "SPAWNED $($p.Name) pid $($p.ProcessId) (parent $($par.Name)) cmd: $($p.CommandLine) at $([math]::Round($sw.Elapsed.TotalSeconds, 1)) s" | Add-Content "$Out/spawned_processes.txt"
                $alive[[int]$p.ProcessId] = $p.Name
            }
        }
    }
    # still running ones; a visible console window while one of them runs = a black window the user sees
    foreach ($id in @($alive.Keys)) { if (-not $byId.ContainsKey([int]$id)) { $alive.Remove($id) } }
    if ($alive.Count -gt 0) {
        # A new visible console window counts only when it is OURS: its process (conhost) or that process's parent is a program the editor / Launcher started
        $vis = @()
        foreach ($w in [CqConsoleWindows]::Visible()) {
            $key = $w.Substring(0, $w.LastIndexOf(':'))
            if ($baseline.ContainsKey($key)) { continue }
            $wpid = [int]$w.Substring($w.LastIndexOf(':') + 1)
            $owner = $byId[$wpid]
            $ownerPar = if ($owner) { $byId[[int]$owner.ParentProcessId] } else { $null }
            $ours = $alive.ContainsKey($wpid) -or ($owner -and $alive.ContainsKey([int]$owner.ParentProcessId)) -or ($ownerPar -and $alive.ContainsKey([int]$ownerPar.ProcessId))
            if (-not $script:logged.ContainsKey($w)) { $script:logged[$w] = 1; "console window $w owner=$($owner.Name) cmd=[$($owner.CommandLine)] parent=$($ownerPar.Name) ours=$ours at $([math]::Round($sw.Elapsed.TotalSeconds, 1)) s" | Add-Content "$Out/console_windows.txt" }
            if ($ours) { $vis += $w }
        }
        if ($vis.Count -gt 0 -and -not $visibleSeen) {
            $visibleSeen = $true
            "VISIBLE CONSOLE WINDOW ($($vis -join ', ')) while running: $(($alive.Values | Sort-Object -Unique) -join ', ') at $([math]::Round($sw.Elapsed.TotalSeconds, 1)) s" | Add-Content "$Out/spawned.txt"
        }
        elseif ($vis.Count -eq 0) { $visibleSeen = $false }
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
