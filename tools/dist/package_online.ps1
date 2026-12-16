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
      - start_demo.bat (GPU GS env + single-seat demo launch; cd's to its folder)
      - runner_config/settings.ini ([data] required-data record + [nat] mode=off)
      - collect_failure_logs.ps1 (failure-evidence collection, bundled)
      - HokutoLauncher.exe (GUI/CLI launcher: offline/online selection,
        settings persistence to runner_config/settings.ini; built fresh from
        tools/launcher/Launcher.cs by tools/launcher/build_launcher.ps1)
    Verification run is separate (see docs/ai/reference/dist-packaging.md);
    this script only assembles.
.PARAMETER OutName
    Package folder name under scratch/dist (default hokuto_online_<yyyyMMdd>).
.LINK
    docs/ai/reference/online-match-runbook.md
#>
[CmdletBinding()]
param(
    [string]$ExeBuildDir = "scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release",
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

# ---- settings.ini (runner reads runner_config/settings.ini RELATIVE TO CWD;
# ps2_settings.cpp DefaultConfigPath). Placed under runner_config\ so the
# runner actually loads it (a package-root settings.ini is never read).
# [data] keys are an informational record of the required-data layout (the
# runner-side [data] check is design-only per hk_b design draft 2026-12-16;
# kKeys has no [data] section, so they are ignored harmlessly). [nat] mode is
# functional (kKeys -> PS2X_GGPO_NAT). Written BOM-LESS: a BOM would blind
# ParseIniFile to the first section header (global rule: no Set-Content BOM).
$settingsDir = Join-Path $pkg "runner_config"
New-Item -ItemType Directory -Path $settingsDir -Force | Out-Null
$settings = @"
[data]
hk_b = data\hk_b.bin
require_hk_b = 1
[nat]
mode = off
"@
[System.IO.File]::WriteAllText((Join-Path $settingsDir "settings.ini"), $settings, (New-Object System.Text.UTF8Encoding($false)))
Write-Output "package: runner_config/settings.ini written ([data]+[nat], BOM-less)"
Copy-Item -LiteralPath (Join-Path $root "tools\dist\collect_failure_logs.ps1") -Destination $pkg
Write-Output "package: collect_failure_logs.ps1 bundled (failure-evidence collection)"

# ---- launcher (user decision 2026-12-16: the package ships a double-click
# launcher; online mode selectable from it, settings persisted to
# runner_config\settings.ini). Built fresh from source (current Launcher.cs)
# with the .NET Framework csc - no extra runtime on the target machine.
& (Join-Path $root "tools\launcher\build_launcher.ps1")
if ($LASTEXITCODE -ne 0) { Write-Output "package: launcher build FAILED (exit $LASTEXITCODE)"; exit 5 }
$launcherExe = Join-Path $root "scratch\launcher\HokutoLauncher.exe"
if (-not (Test-Path -LiteralPath $launcherExe)) { Write-Output "package: HokutoLauncher.exe missing after build"; exit 5 }
Copy-Item -LiteralPath $launcherExe -Destination $pkg
Write-Output "package: copied HokutoLauncher.exe (launcher)"

# ---- required-data existence check (startup guard, design 2026-12-16) ----
$hb = Join-Path $pkg "data\hk_b.bin"
if (-not (Test-Path -LiteralPath $hb)) {
    Write-Output "package: REQUIRED DATA MISSING: data\hk_b.bin (game stalls at IOP module load without it)"
    exit 4
}
Write-Output "package: required-data check OK (data\hk_b.bin present)"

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

## Run (launcher - recommended)

Double-click **HokutoLauncher.exe** in this folder:
  - Offline: single-seat demo (GPU GS).
  - Online: 2P battle - Seat 1 (Host) or Seat 2 (Join); connection Direct
    (peer IP + port) or NAT auto (server IP:PORT + room); frame delay
    (input delay); charselect sync; local input (runner default / script /
    hid + pad VID:PID). "Save settings" persists to
    runner_config\settings.ini (also read by manual runner launches);
    "Launch" starts the runner with those settings.
Runs on the Windows built-in .NET Framework - no extra runtime to install.
GPU GS required (pcsx2gs); CPU GS forbidden (user decision 2026-12-11).

## Run (single-seat demo, GPU GS - without the launcher)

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

## Online 2P / external connection (hole-punch / relay ONLY)

Connection means are automatic hole-punch / relay only (user decision
2026-12-16): NO Tailscale, NO mediator VPS. The rendezvous/relay mediator
(tools/net/nat_server.py) runs on a user-chosen reachable host (not a VPS);
the agent does not deploy or contract it.

Laptop-side prep:
  1. This folder (exe + runtime DLLs incl. GGPO.dll + pcsx2gs.dll + resources/
      + runner_config\settings.ini + data/). GPU GS required (pcsx2gs); CPU GS
      forbidden. start_demo.bat cd's to its own folder, so launch from anywhere.
  2. Firewall (admin PowerShell, after user approval), peer-IP scoped, Private:
     New-NetFirewallRule -DisplayName "GGPO UDP 25500-25501" -Direction Inbound
       -Action Allow -Protocol UDP -LocalPort 25500-25501 -Profile Private
       -RemoteAddress <peer-ip>
     Verify: tools/run/check_ggpo_firewall.ps1 -PortBase 25500 (exit 0 = OK).
  3. Connect (auto = hole-punch, relay fallback after 20s timeout):
     seat wrapper / bat env: PS2X_GGPO_MODE=online, PS2X_GGPO_SEAT=<1|2>,
     PS2X_GGPO_PORT=<25500|25501>, PS2X_GGPO_NAT=auto,
     PS2X_GGPO_NAT_SERVER=<server-ip>:47600, PS2X_GGPO_ROOM=<room>,
     plus the 4 GS env vars (PS2X_GS_BACKEND=pcsx2 etc.).

PASS criteria (log evidence): [gs-backend] mode=gpu; [nat] mode=...;
[ggpo:event] 1000->1001->1002->1003 + [online] battle entry session established;
[online] loop end frames=N inBattle=1 (both seats); launch-runner result=success exit=0.
FAIL triage: firewall -> port/peer mismatch -> server reachability (UDP: check
server JOIN line) -> NAT type (punch fail -> auto relay fallback) -> line quality.

## Operations (laptop-side)

Pad button map (PlayStation layout; script/synthetic input uses the same names):
  face: SQUARE / TRIANGLE / CROSS / CIRCLE (attack / heavy / kick / special in this
  title); D-pad: DOWN / UP / LEFT / RIGHT; START / SELECT; L1 / L2 / R1 / R2.
  Real DualSense HID: -LocalInput hid -PadVidPid 054C:0DF2 (or your VID:PID).

VS 2P consecutive-match flow (verified 2026-12-16, run vs2pv_rematch):
  charselect (scene=1) -> pick char + START -> battle (scene=2) -> match ends ->
  post-combat screen "1WIN / PLAYER SELECT / STAGE SELECT" (still scene=2) ->
  rematch input (START) -> charselect return (scene=1, session shutdown) ->
  rematch confirm (START) -> 2nd battle (scene=2, new session, entry-gate MATCH).
  The scene!=2 session-end signal fires at the charselect return; a rematch input is
  required to leave the post-combat screen.

Input-delay / launch guidance:
  Staggered 2-seat launch: -SeatLaunchDelaySec=8 (seat2 joins after seat1). Charselect
  sync: PS2X_ONLINE_CHARSELECT_SYNC=1. Live latency: watch [ggpo:peer-stats] and
  code=1005 frames_ahead trend; increasing trend = drift.

C1 EE-timer lazy evaluation (ADOPTED - default ON since 2026-12-16):
  The runner uses deferred advanceEeTimers with the full flush rule set
  (PS2X_EE_LAZY_FLUSH=31: READ/WRITE/QUERY/VBLANK/DEADLINE) by default.
  Determinism verified on the judged Release LTCG build (gate hash
  0x15adf9999b186a51, cross-run 16496/16496 exact match, post-flip gate
  re-verification passed). Disable path preserved for debugging:
  PS2X_EE_TIMER_LAZY=0 (trajectory identical; escape hatch only).
  Reference: docs/ai/decisions/2026-12-16-c1-adoption-default-on.md

C2a iopRam dead-buffer clear (ADOPTED - default since 2026-12-16):
  saveStateRemainder skips the iopRam mirror copy - a dead buffer that is
  always zero (the real IOP RAM lives in iopState). Determinism gate
  re-verified on the judged Release LTCG build (entry hash
  0x15adf9999b186a51, cross-run exact match, drift 0); save-prof shows the
  iopRam section at 0 us/save (was 234-298 us/save).
  Reference: docs/ai/decisions/2026-12-16-c2a-iopram-clear-default-on.md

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
- settings.ini lives at runner_config\settings.ini (the runner's fixed lookup
  path, relative to the working directory - ps2_settings DefaultConfigPath).
  [nat] mode=off is the explicit default; [data] records the required-data
  layout (informational; the package-side existence check guards data\hk_b.bin).
- HokutoLauncher.exe CLI (scripted verification; mirrors the seat wrappers):
  --mode online|offline --seat 1|2 --port N --peer IP:PORT
  --nat auto --nat-server IP:PORT --room ID --frame-delay N
  --charselect-sync 0|1 --local-input script|hid --pad-vid-pid V:P
  --online-target-frames N --connect-timeout-ms N --input-script FILE
  --nav SPEC --state-load-at N --state-load-path P --print-env
  --launch [--no-wait] [--no-save] [--log-prefix PREFIX].
  Harness-only flags (input script / nav / state load) are CLI-only; the GUI
  never injects them. CLI --launch captures runner stdout/stderr to
  logs\runner_{out,err}.log (or <prefix>_*.log) and returns the runner exit
  code; GUI launch does not redirect (no log capture by design). The exe is
  GUI-subsystem: from scripts use Start-Process -Wait -PassThru (a bare '&'
  call returns immediately and does not set $LASTEXITCODE).
"@
[System.IO.File]::WriteAllText((Join-Path $pkg "README.md"), $readme, (New-Object System.Text.UTF8Encoding($false)))
Write-Output "package: README.md written ($($manifest.Count) files listed, BOM-less)"

# ---- start_demo.bat ----------------------------------------------------------
$bat = @"
@echo off
setlocal
cd /d "%~dp0"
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

# ---- zip (final distributable artifact; dated filename) ----------------------
# 2026-12-16 (c2a): exe = c2a_itr_release_build artifact (vendor main 23884a6
# = C1 + #1 code + #2a + INPUT_TRACE instrumentation, default OFF). C1 lazy +
# flush mask 31 DEFAULT ON + C2a iopRam clear DEFAULT (user decisions
# 2026-12-16); #2a determinism gate re-verification on .114 before packaging
# (entry hash 0x15adf9999b186a51, cross-run exact match, drift 0). Previous
# flip pkg (hokuto_online_20261216_flip, manifest 81c6e23af9f9501b, vendor
# 0ab0a64) kept untouched as fallback. Disable paths preserved:
# PS2X_EE_TIMER_LAZY=0 (escape hatch; trajectory identical). Launcher =
# HokutoLauncher.exe built fresh by tools/launcher/build_launcher.ps1
# (user decision 2026-12-16: package includes the launcher).
$zipPath = Join-Path $root ("scratch/dist/" + $OutName + ".zip")
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($pkg, $zipPath, [System.IO.Compression.CompressionLevel]::Optimal, $false)
$zipItem = Get-Item -LiteralPath $zipPath
$zipSha = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash
Write-Output ("package: zip -> {0} ({1} MB) SHA256={2}" -f $zipPath, [math]::Round($zipItem.Length/1MB,1), $zipSha)
Write-Output "package: DONE -> $pkg (+ zip)"
exit 0