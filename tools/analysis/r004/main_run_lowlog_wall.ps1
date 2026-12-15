param([string]$DumpDir = 'scratch/r023_main_lowlog_wall')
$env:PS2X_CALLBACK_STACK_DIAG = '1'
$env:PS2X_GUEST_HEAP_GUARD = '0'
$env:PS2X_SCHED_DETERMINISTIC = '1'
$env:PS2X_STATE_HASH = '100'
$env:PS2X_R013_STALL_DUMP = '1'
$env:PS2X_R013_STALL_SAMPLES = '60'
$env:PS2X_R013_STALL_SAMPLE_TICKS = '300'
$env:PS2X_R013_DUMP_DIR = $DumpDir
Remove-Item Env:PS2X_MAIN_PRIORITY_DIAG -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_MAIN_PRIORITY_DIAG_FROM_VBLANK -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_MAIN_PRIORITY_DIAG_MAX -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_MAIN_SEMA_DIAG -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_MAIN_SEMA_DIAG_FROM_VBLANK -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_MAIN_SEMA_DIAG_MAX -ErrorAction SilentlyContinue
$env:PS2X_GPU_READBACK_DIAG = '1'
$env:PS2X_GS_BACKEND = 'pcsx2'
$env:PS2X_GS_AUTHORITATIVE = '1'
$env:PS2X_PCSX2GS_DLL = 'scratch\build\pcsx2gs\Release\pcsx2gs.dll'
$env:PS2X_PCSX2GS_RESOURCES = 'scratch\vendor_unified\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources'
$env:PS2X_PCSX2GS_CACHE = 'scratch\pcsx2gs_cache'
$env:PS2X_PCSX2GS_SCALE = '1'
$env:PS2X_PCSX2GS_VSYNC = '0'
& "scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe" "scratch/extracted/SLPM_666.60"
exit $LASTEXITCODE
