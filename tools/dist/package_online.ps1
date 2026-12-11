<#
.SYNOPSIS
    Assemble the private-use distribution package: single folder, runnable,
    original game data included (user instruction 2026-12-11: private use,
    no exclusion of source data). Repo-untracked output (game-derived files
    never enter git; see AGENTS.md input-data rules).
.DESCRIPTION
    Copies from the current dev build tree into scratch/dist/<OutName>/:
      - ps2EntryRunner.exe + all runtime DLLs beside it (ffmpeg/brotli/
        freetype/harfbuzz/OpenEXR/Imath/jxl/libwebp/SDL2/zlib/GGPO)
      - pcsx2gs.dll (GPU GS backend)
      - GS resources folder (fonts/shaders)
      - game data: the full scratch/extracted/ set (SLPM_666.60 ELF +
        hk_b.bin + modules + SYSTEM.CNF + idx/ico) - the game reads
        \DATA\HK_B.BIN through the CD syscall (CD.cpp), so the whole set
        belongs next to the ELF
      - README.md (manifest + run instructions + legal notice)
      - start_demo.bat (GPU GS env + single-seat demo launch)
    Verification run is separate (see docs/ai/reference/dist-packaging.md
    once written); this script only assembles.
.PARAMETER OutName
    Package folder name under scratch/dist (default hokuto_online_<yyyyMMdd>).
.LINK
    docs/ai/reference/online-match-runbook.md
#>
[CmdletBinding()]
param(
    [string]$ExeBuildDir = "scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime",
    [string]$Pcsx2GsDir = "scratch/build/pcsx2gs/Release",
    [string]$GsResources = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources",
    [string]$ExtractedDir = "scratch/extracted",
    [string]$OutName = ""
)
$ErrorActionPreference = "Stop"
$root = "S:\Documents\Kilo_Commons\HokutoConvert"
Set-Location $root
if (-not $OutName) { $OutName = "hokuto_online_" + (Get-Date -Format "yyyyMMdd") }
$pkg = Join-Path $root "scratch/dist/$OutName"

# ---- prechecks -------------------------------------------------------------
$fail = @()
foreach ($pair in @(@("exe build dir", $ExeBuildDir), @("pcsx2gs dir", $Pcsx2GsDir),
        @("gs resources", $GsResources), @("extracted data", $ExtractedDir))) {
    if (-not (Test-Path -LiteralPath (Join-Path $root $pair[1]))) { $fail += "$($pair[0]) missing: $($pair[1])" }
}
$exe = Join-Path $root (Join-Path $ExeBuildDir "ps2EntryRunner.exe")
if (-not (Test-Path -LiteralPath $exe)) { $fail += "ps2EntryRunner.exe missing in $ExeBuildDir" }
if ($fail.Count -gt 0) {
    Write-Output "package: PRECHECK FAILED"
    $fail | ForEach-Object { Write-Output "  - $_" }
    exit 2
}
if (Test-Path -LiteralPath $pkg) {
    Write-Output "package: target already exists: $pkg (delete or choose another -OutName)"
    exit 3
}
New-Item -ItemType Directory -Path $pkg -Force | Out-Null
Write-Output "package: assembling into $pkg"

# ---- runner + runtime DLLs --------------------------------------------------
Copy-Item -LiteralPath $exe -Destination $pkg
$dlls = Get-ChildItem -LiteralPath (Join-Path $root $ExeBuildDir) -Filter *.dll -File
foreach ($d in $dlls) { Copy-Item -LiteralPath $d.FullName -Destination $pkg }
Write-Output "package: copied exe + $($dlls.Count) runtime DLLs"

# ---- GPU GS backend ---------------------------------------------------------
$gsDll = Join-Path $root (Join-Path $Pcsx2GsDir "pcsx2gs.dll")
if (-not (Test-Path -LiteralPath $gsDll)) { Write-Output "package: pcsx2gs.dll missing"; exit 2 }
Copy-Item -LiteralPath $gsDll -Destination $pkg
Copy-Item -LiteralPath (Join-Path $root $GsResources) -Destination (Join-Path $pkg "resources") -Recurse
Write-Output "package: copied pcsx2gs.dll + resources"

# ---- game data (original, private use - included by user decision) ---------
# Copy the FULL extracted tree, NOT just top-level files: the guest needs the
# directory structure (data\hk_b.bin, modules\module.pak, icon\, mc0\, mc1\)
# because the game searches \MODULES\MODULE.PAK;1 etc. through the CD stub
# (case-insensitive component resolution in Support.h registerCdFile). Flat
# files alone stall the IOP module load - found via pkg_verify 2026-12-11
# (diagA/diagB: package dir stalled on MODULE.PAK search, extracted dir OK).
$dataBytes = (Get-ChildItem -LiteralPath (Join-Path $root $ExtractedDir) -Recurse -File |
    Measure-Object Length -Sum).Sum
Copy-Item -Path (Join-Path $root "$ExtractedDir\*") -Destination $pkg -Recurse -Force
$dataFiles = Get-ChildItem -LiteralPath $pkg -Recurse -File |
    Where-Object { $_.FullName.Substring($pkg.Length + 1) -match '^(data|modules|icon|mc0|mc1)\\|^(SLPM_666\.60|SYSTEM\.CNF|hk_b\.bin|data_hk_i\.idx|modules_ioprp310\.img|modules_module\.pak|icon_ICON\.ICO)$' }
Write-Output "package: copied game data tree ($($dataFiles.Count) files, $([math]::Round($dataBytes/1MB)) MB source)"

# ---- README ------------------------------------------------------------------
$manifest = @()
Get-ChildItem -LiteralPath $pkg -Recurse -File | ForEach-Object {
    $manifest += [pscustomobject]@{
        Path = $_.FullName.Substring($pkg.Length + 1)
        MB   = [math]::Round($_.Length / 1MB, 2)
    }
}
$readme = @"
# Hokuto no Ken - online battle reproduction (private-use package)

PS2 "Hokuto no Ken - Shinjudou Souousei KenGou Retsuden" (SLPM-66660) battle
reproduction as a Windows-native app. PRIVATE USE package: contains original
game data by user decision (2026-12-11). Do NOT distribute publicly without
copyright/trademark/asset licensing clearance (docs/PROJECT_SPEC.md S17).

## Run (single-seat demo, GPU GS)

    start_demo.bat

or manually from this folder:

    set PS2X_GS_BACKEND=pcsx2
    set PS2X_GS_AUTHORITATIVE=1
    set PS2X_PCSX2GS_DLL=pcsx2gs.dll
    set PS2X_PCSX2GS_RESOURCES=resources
    set PS2X_PCSX2GS_CACHE=gs_cache
    set PS2X_PCSX2GS_VSYNC=0
    ps2EntryRunner.exe SLPM_666.60

CPU GS is forbidden (user decision 2026-12-11): GPU init failure aborts.

## Online 2P (from the project repo, not bundled here)

Use tools/run/online_battle_start.ps1 from the project working tree
(docs/ai/reference/online-match-runbook.md). NAT traversal (rendezvous/relay)
requires tools/net/nat_server.py running somewhere reachable (deployment is a
pending user decision; see docs/ai/reference/nat-traversal-design.md).

## Contents

$($manifest | ForEach-Object { "- $($_.Path) ($($_.MB) MB)" } | Out-String)

Total: $(($manifest | Measure-Object MB -Sum).Sum) MB in $($manifest.Count) files.

## Notes

- Game data keeps the FULL extracted tree: guest path structure (data\,
  modules\, icon\, mc0\, mc1\) plus the flat legacy files. The game searches
  \MODULES\MODULE.PAK;1 / \DATA\HK_B.BIN through the CD stub, so the
  directory structure is REQUIRED (flat-only layout stalls the IOP module
  load - pkg_verify 2026-12-11). Keep the set intact.
- Controller mapping: optional runner_config/controller_map.ini in the working
  directory; built-in defaults apply without it.
- GGPO.dll is required for online modes (bundled beside the exe).
"@
Set-Content -LiteralPath (Join-Path $pkg "README.md") -Value $readme -Encoding UTF8
Write-Output "package: README.md written ($($manifest.Count) files listed)"

# ---- start_demo.bat ----------------------------------------------------------
$bat = @"
@echo off
setlocal
set PS2X_GS_BACKEND=pcsx2
set PS2X_GS_AUTHORITATIVE=1
set PS2X_PCSX2GS_DLL=%~dp0pcsx2gs.dll
set PS2X_PCSX2GS_RESOURCES=%~dp0resources
set PS2X_PCSX2GS_CACHE=%~dp0gs_cache
set PS2X_PCSX2GS_VSYNC=0
"%~dp0ps2EntryRunner.exe" SLPM_666.60
endlocal
"@
Set-Content -LiteralPath (Join-Path $pkg "start_demo.bat") -Value $bat -Encoding ASCII
Write-Output "package: DONE -> $pkg"
exit 0