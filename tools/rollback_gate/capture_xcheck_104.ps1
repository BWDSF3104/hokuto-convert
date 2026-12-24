# tools/rollback_gate/capture_xcheck_104.ps1 - KI-20261224-01 capture-path
# cross-check: launch 2 seats (same recipe as visual_battle_diag_104.ps1,
# target 12000), then PrintWindow-screenshot the seat1 "PCSX2 GS" child
# window right after each [r013:capture] vblank marker appears in its log,
# to compare the real window display against the pcsx2gs::snapshot PNGs.
# Usage: pwsh -NoProfile -File tools/rollback_gate/capture_xcheck_104.ps1
#        [-TargetFrames <int, default 12000>]
# Requires the canonical release_ltcg exe and the judge2 asset; throws
# (fail-fast) if any prerequisite file is missing. Writes snapshot PNGs to
# scratch/capture_xcheck/seat{1,2}/ and window shots to
# scratch/capture_xcheck/win_f<tick>.png for ticks 7900/8000/9000/10000.
param([int]$TargetFrames = 12000)
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
Set-Location -LiteralPath $root
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg\ps2xRuntime\Release\ps2EntryRunner.exe"
$asset = Join-Path $root "scratch\runs\vs2p\asset_vs2p_charselect_p2_judge2.bin"
$launcher = Join-Path $root "tools\run\online_seat_launch.ps1"
foreach ($req in @(@('exe', $exe), @('asset', $asset), @('asset.cdreg', $asset + ".cdreg"), @('launcher', $launcher))) {
    if (-not (Test-Path -LiteralPath $req[1])) { throw "missing $($req[0]): $($req[1])" }
}
$outDir = Join-Path $root "scratch\capture_xcheck"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
# Clear stale logs/captures from previous runs first: the marker poll below
# reads the seat log files, and leftover markers would trigger shots
# against a not-yet-running seat (observed 2026-12-24, run 104i).
foreach ($f in @("capture_xcheck_seat1_out.log", "capture_xcheck_seat1_err.log",
                 "capture_xcheck_seat2_out.log", "capture_xcheck_seat2_err.log")) {
    Remove-Item -LiteralPath (Join-Path $root "scratch\$f") -Force -ErrorAction SilentlyContinue
}
Remove-Item -LiteralPath (Join-Path $outDir "win_*.png") -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath (Join-Path $outDir "seat1"), (Join-Path $outDir "seat2") -Recurse -Force -ErrorAction SilentlyContinue
$captureFrames = "7800,7850,7900,8000,9000,10000"
$common = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $launcher,
            '-TargetFrames', "$TargetFrames", '-ObsChecksum',
            '-StateLoadAt', '800', '-StateLoadPath', $asset,
            '-ExePath', $exe, '-TimeoutMs', '900000', '-ConnectTimeoutMs', '600000',
            '-CaptureFrames', $captureFrames)
$aa1 = $common + @('-Seat', '1', '-LogPrefix', 'capture_xcheck_seat1', '-CaptureDir', "scratch\capture_xcheck\seat1")
$aa2 = $common + @('-Seat', '2', '-LogPrefix', 'capture_xcheck_seat2', '-CaptureDir', "scratch\capture_xcheck\seat2")
$p1 = Start-Process -FilePath "powershell" -ArgumentList $aa1 -PassThru -NoNewWindow
Start-Sleep -Seconds 2
$p2 = Start-Process -FilePath "powershell" -ArgumentList $aa2 -PassThru -NoNewWindow

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class Win32Shot {
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr param);
    public delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr param);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumWindowsProc cb, IntPtr param);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr hWnd, System.Text.StringBuilder sb, int max);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint flags);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }
}
"@ -ErrorAction Stop

function Find-GsWindow {
    # The PCSX2 GS surface is a WS_CHILD window (gs_pcsx2_backend.cpp), so
    # EnumWindows alone never sees it: walk top-level windows and their
    # children. Collect matches via $global (script-scope sharing inside
    # the delegate did not persist in the earlier attempt).
    $global:gsHwnds = @()
    $matchCb = [Win32Shot+EnumWindowsProc]{
        param([IntPtr]$h, [IntPtr]$p)
        $sb = New-Object System.Text.StringBuilder 256
        [Win32Shot]::GetWindowTextW($h, $sb, 256) | Out-Null
        if ($sb.ToString() -match "PCSX2 GS") { $global:gsHwnds += $h }
        return $true
    }
    $topCb = [Win32Shot+EnumWindowsProc]{
        param([IntPtr]$h, [IntPtr]$p)
        [Win32Shot]::EnumChildWindows($h, $matchCb, [IntPtr]::Zero) | Out-Null
        return $true
    }
    [Win32Shot]::EnumWindows($topCb, [IntPtr]::Zero) | Out-Null
    if ($global:gsHwnds.Count -gt 0) { return [System.IntPtr]($global:gsHwnds[0]) }
    return [System.IntPtr]::Zero
}

function Get-WinRect([IntPtr]$hWnd) {
    $rect = New-Object Win32Shot+RECT
    if (-not [Win32Shot]::GetWindowRect($hWnd, [ref]$rect)) { return $null }
    if ($rect.Right - $rect.Left -le 0 -or $rect.Bottom - $rect.Top -le 0) { return $null }
    return $rect
}
function Shoot([IntPtr]$hWnd, [string]$path) {
    $rect = Get-WinRect $hWnd
    if ($null -eq $rect) { return $false }
    $w = $rect.Right - $rect.Left; $h = $rect.Bottom - $rect.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    $ok = [Win32Shot]::PrintWindow($hWnd, $hdc, 2)  # PW_RENDERFULLCONTENT
    $g.ReleaseHdc($hdc); $g.Dispose()
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    Write-Output "  printwindow f-rect=${w}x${h} ok=$ok"
    return $ok
}
function Shoot-Screen([IntPtr]$hWnd, [string]$path) {
    # Composited desktop pixels at the window rect: what a human sees.
    $rect = Get-WinRect $hWnd
    if ($null -eq $rect) { return $false }
    $w = $rect.Right - $rect.Left; $h = $rect.Bottom - $rect.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, $bmp.Size)
    $g.Dispose()
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    Write-Output "  screen f-rect=${w}x${h}"
    return $true
}

$targets = @(7900, 8000, 9000, 10000)
$shot = @{}
$deadline = (Get-Date).AddSeconds(840)
$seat1Log = Join-Path $root "scratch\capture_xcheck_seat1_out.log"
$seat1Err = Join-Path $root "scratch\capture_xcheck_seat1_err.log"
while ((Get-Date) -lt $deadline -and $targets.Count -gt 0) {
    $text = ""
    foreach ($f in @($seat1Log, $seat1Err)) {
        if (Test-Path -LiteralPath $f) { $text += (Get-Content -LiteralPath $f -Raw -ErrorAction SilentlyContinue) }
    }
    foreach ($t in @($targets)) {
        if ($text -match "\[r013:capture\] vblank=$t ") {
            $hwnd = [System.IntPtr]::Zero
            for ($attempt = 0; $attempt -lt 5 -and ($hwnd -eq [System.IntPtr]::Zero -or $null -eq $hwnd); $attempt++) {
                $hwnd = Find-GsWindow
                if ($hwnd -and $hwnd -ne [System.IntPtr]::Zero) { break }
                Start-Sleep -Seconds 1
            }
            if ($hwnd -and $hwnd -ne [System.IntPtr]::Zero) {
                $path = Join-Path $outDir "win_f$t.png"
                $ok = Shoot $hwnd $path
                Shoot-Screen $hwnd (Join-Path $outDir "win_f${t}_screen.png")
                Write-Output "window shot f$t hwnd=$hwnd printwindow=$ok -> $path"
                $shot[$t] = $path
            } else {
                Write-Output "window shot f$t FAILED: no PCSX2 GS window found"
                if (-not $script:dumpedInventory) {
                    $script:dumpedInventory = $true
                    $global:inv = @()
                    $invCb = [Win32Shot+EnumWindowsProc]{
                        param([IntPtr]$h, [IntPtr]$p)
                        $sb = New-Object System.Text.StringBuilder 256
                        [Win32Shot]::GetWindowTextW($h, $sb, 256) | Out-Null
                        $pid2 = 0; [Win32Shot]::GetWindowThreadProcessId($h, [ref]$pid2) | Out-Null
                        $global:inv += "top hwnd=$h pid=$pid2 title='$($sb.ToString())'"
                        $childCb = [Win32Shot+EnumWindowsProc]{
                            param([IntPtr]$c, [IntPtr]$q)
                            $csb = New-Object System.Text.StringBuilder 256
                            [Win32Shot]::GetWindowTextW($c, $csb, 256) | Out-Null
                            $global:inv += "  child hwnd=$c title='$($csb.ToString())'"
                            return $true
                        }
                        [Win32Shot]::EnumChildWindows($h, $childCb, [IntPtr]::Zero) | Out-Null
                        return $true
                    }
                    [Win32Shot]::EnumWindows($invCb, [IntPtr]::Zero) | Out-Null
                    Write-Output "window inventory at f${t}:"
                    $global:inv | Where-Object { $_ -match "PCSX2|ps2|runner|GS|Hokuto|北斗" } | ForEach-Object { Write-Output "  $_" }
                    Write-Output "  (inventory total: $($global:inv.Count) lines)"
                }
            }
            $targets = $targets | Where-Object { $_ -ne $t }
        }
    }
    if ($p1.HasExited -and $p2.HasExited) { break }
    Start-Sleep -Seconds 1
}
$p1.WaitForExit(); $p2.WaitForExit()
Write-Output "window shots taken: $($shot.Keys -join ',')"
Write-Output "xcheck done (seat exits: $($p1.ExitCode)/$($p2.ExitCode))"
