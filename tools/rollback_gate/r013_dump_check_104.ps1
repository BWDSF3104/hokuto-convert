# tools/rollback_gate/r013_dump_check_104.ps1 - Traditional R013 dump
# cross-check (the 2026-12-06 battle frame.png method): host-loop run with
# PS2X_R013_TARGET_VBLANK, GPU authoritative, frame.png taken from the GS
# display buffer via read_local (primary), saveVram, then snapshot fallback.
# Independent of the GGPO step() online-capture path. Usage:
#   pwsh -NoProfile -File tools/rollback_gate/r013_dump_check_104.ps1 `
#     [-Targets 8000,13700] [-ExePath <path, default canonical release_ltcg>]
# Throws (fail-fast) if prerequisites are missing or a run exits non-zero.
param(
    [int[]]$Targets = @(8000, 13700),
    [string]$ExePath = "scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe"
)
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
Set-Location -LiteralPath $root
$gsDll = "scratch/build/pcsx2gs/Release/pcsx2gs.dll"
$gsResources = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources"
$launcher = Join-Path $root "tools\run\launch_runner.ps1"
foreach ($req in @(@('exe', $ExePath), @('iso', "scratch/extracted/SLPM_666.60"), @('gsDll', $gsDll), @('gsResources', $gsResources), @('launcher', $launcher))) {
    $p = if ($req[1] -match '^[A-Za-z]:\\') { $req[1] } else { Join-Path $root $req[1] }
    if (-not (Test-Path -LiteralPath $p)) { throw "missing $($req[0]): $($req[1])" }
}
foreach ($target in $Targets) {
    $dumpDir = "scratch/r013_check_$target"
    $envJson = @{
        PS2X_GS_BACKEND        = "pcsx2"
        PS2X_GS_AUTHORITATIVE  = "1"
        PS2X_PCSX2GS_DLL       = $gsDll
        PS2X_PCSX2GS_RESOURCES = $gsResources
        PS2X_PCSX2GS_VSYNC     = "0"
        PS2X_R013_TARGET_VBLANK = "$target"
        PS2X_R013_DUMP_DIR     = $dumpDir
    } | ConvertTo-Json -Compress
    Write-Output "r013 dump target=$target dumpDir=$dumpDir"
    & pwsh -NoProfile -File $launcher -ExePath $ExePath -Arguments "scratch/extracted/SLPM_666.60" `
        -EnvironmentJson $envJson -TimeoutMs 900000 -LogPrefix "r013_check_$target"
    if ($LASTEXITCODE -ne 0) { throw "launch_runner failed for target $target (exit $LASTEXITCODE)" }
    $meta = Join-Path $root "$dumpDir\meta.txt"
    $png = Join-Path $root "$dumpDir\frame.png"
    if (Test-Path -LiteralPath $meta) {
        Get-Content -LiteralPath $meta | Where-Object { $_ -match '^frame' } | ForEach-Object { Write-Output "  meta: $_" }
    } else { Write-Output "  meta MISSING: $meta" }
    if (Test-Path -LiteralPath $png) {
        $i = Get-Item -LiteralPath $png
        Write-Output "  frame.png: $($i.Length) bytes, $($i.LastWriteTime)"
    } else { Write-Output "  frame.png MISSING: $png" }
}
Write-Output "r013 dump check done"
