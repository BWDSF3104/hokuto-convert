param([string]$TargetVblank = '30700', [string]$DumpDir = 'scratch/r013_ff_dump')
$env:PS2X_CALLBACK_STACK_DIAG = '1'
$env:PS2X_R004_DIAG_STOP = '1'
$env:PS2X_STATE_HASH = '100'
$env:PS2X_R013_TARGET_VBLANK = $TargetVblank
$env:PS2X_R013_MINIMAL_PRESENT = '1'
$env:PS2X_R013_DUMP_DIR = $DumpDir
$env:PS2X_GPU_READBACK_DIAG = '1'
$env:PS2X_GS_BACKEND = 'pcsx2'
$env:PS2X_GS_AUTHORITATIVE = '1'
$env:PS2X_PCSX2GS_DLL = 'scratch\build\pcsx2gs\Release\pcsx2gs.dll'
$env:PS2X_PCSX2GS_RESOURCES = 'scratch\vendor_unified\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources'
$env:PS2X_PCSX2GS_CACHE = 'scratch\pcsx2gs_cache'
$env:PS2X_PCSX2GS_SCALE = '1'
$env:PS2X_PCSX2GS_VSYNC = '0'
pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode run
