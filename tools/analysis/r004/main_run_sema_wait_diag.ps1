param([string]$DumpDir = 'scratch/r021_main_sema_wait_diag')
$env:PS2X_CALLBACK_STACK_DIAG = '1'
$env:PS2X_GUEST_HEAP_GUARD = '0'
$env:PS2X_SCHED_DETERMINISTIC = '1'
$env:PS2X_STATE_HASH = '100'
$env:PS2X_R013_STALL_DUMP = '1'
$env:PS2X_R013_STALL_SAMPLES = '20'
$env:PS2X_R013_STALL_SAMPLE_TICKS = '120'
$env:PS2X_R013_DUMP_DIR = $DumpDir
$env:PS2X_MAIN_PRIORITY_DIAG = '1'
$env:PS2X_MAIN_PRIORITY_DIAG_FROM_VBLANK = '10000'
$env:PS2X_MAIN_PRIORITY_DIAG_MAX = '400'
$env:PS2X_MAIN_SEMA_DIAG = '1'
$env:PS2X_MAIN_SEMA_DIAG_FROM_VBLANK = '10000'
$env:PS2X_MAIN_SEMA_DIAG_MAX = '3000'
$env:PS2X_GPU_READBACK_DIAG = '1'
$env:PS2X_GS_BACKEND = 'pcsx2'
$env:PS2X_GS_AUTHORITATIVE = '1'
$env:PS2X_PCSX2GS_DLL = 'scratch\build\pcsx2gs\Release\pcsx2gs.dll'
$env:PS2X_PCSX2GS_RESOURCES = 'scratch\vendor_unified\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources'
$env:PS2X_PCSX2GS_CACHE = 'scratch\pcsx2gs_cache'
$env:PS2X_PCSX2GS_SCALE = '1'
$env:PS2X_PCSX2GS_VSYNC = '0'
# 0x28a1b4 semaphore wait 診断用: fullenv 採取系。DIAG_STOP なし、jump-in apply なし。
& "scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe" "scratch/extracted/SLPM_666.60"
exit $LASTEXITCODE
