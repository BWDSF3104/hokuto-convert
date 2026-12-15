# verify_sync_identity.ps1 - .104 source vs .114 synced copy (\\192.168.2.114\Build\HokutoConvert)
# SHA256 identity check for the files the Release LTCG judgment build consumes,
# including the C1 probe changes (EeScheduler.cpp / ee_scheduler.h). Run AFTER a
# relay sync (e.g. the relay114_selftest_1 job, which syncs before submit).
# Pure read-only. Exit 0 = all MATCH, exit 1 = any MISMATCH/MISSING.
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$srcRoot = 'S:\Documents\Kilo_Commons\HokutoConvert'
$dstRoot = '\\192.168.2.114\Build\HokutoConvert'

$relFiles = @(
    'scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\lib\Kernel\EeScheduler.cpp',
    'scratch\vendor_unified\PS2Recomp\ps2xRuntime\include\runtime\ee_scheduler.h',
    'scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\main.cpp',
    'scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\launcher\main.cpp',
    'scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\lib\ps2_memory.cpp',
    'scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\lib\ps2_runtime.cpp',
    'tools\build\vs_main_release_ltcg.ps1',
    'tools\build\vs_main_release_ltcg_incremental.ps1',
    'tools\build\source_manifest.py',
    'tools\build\check_run_exe.py',
    'tools\build\verified_release_exes.json'
)

$allMatch = $true
foreach ($rel in $relFiles) {
    $a = Join-Path $srcRoot $rel
    $b = Join-Path $dstRoot $rel
    if (-not (Test-Path -LiteralPath $a)) { Write-Output ("MISSING_SOURCE {0}" -f $rel); $allMatch = $false; continue }
    if (-not (Test-Path -LiteralPath $b)) { Write-Output ("MISSING_SYNCED {0}" -f $rel); $allMatch = $false; continue }
    $ha = (Get-FileHash -LiteralPath $a -Algorithm SHA256).Hash
    $hb = (Get-FileHash -LiteralPath $b -Algorithm SHA256).Hash
    if ($ha -eq $hb) {
        Write-Output ("MATCH {0} sha256={1}" -f $rel, $ha.Substring(0, 16))
    } else {
        Write-Output ("MISMATCH {0} src={1} dst={2}" -f $rel, $ha.Substring(0, 16), $hb.Substring(0, 16))
        $allMatch = $false
    }
}

# C1 probe marker presence (env-gated lazy EE timer evaluation, default OFF).
$markerFiles = @(
    'scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\lib\Kernel\EeScheduler.cpp',
    'scratch\vendor_unified\PS2Recomp\ps2xRuntime\include\runtime\ee_scheduler.h'
)
foreach ($rel in $markerFiles) {
    $a = Join-Path $srcRoot $rel
    $b = Join-Path $dstRoot $rel
    if (-not (Test-Path -LiteralPath $a) -or -not (Test-Path -LiteralPath $b)) { continue }
    $ma = Select-String -LiteralPath $a -Pattern 'PS2X_EE_TIMER_LAZY' -SimpleMatch -Quiet
    $mb = Select-String -LiteralPath $b -Pattern 'PS2X_EE_TIMER_LAZY' -SimpleMatch -Quiet
    if ($ma -and $mb) {
        Write-Output ("PROBE_MARKER_PRESENT {0} (src+dst)" -f $rel)
    } else {
        Write-Output ("PROBE_MARKER_MISSING {0} src={1} dst={2}" -f $rel, $ma, $mb)
        $allMatch = $false
    }
}

if ($allMatch) { Write-Output 'sync_identity=ALL_MATCH'; exit 0 }
Write-Output 'sync_identity=MISMATCH_FOUND'; exit 1
