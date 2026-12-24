param(
    [ValidateSet("configure", "build")]
    [string]$Mode = "build",
    [string]$SourceDir = "scratch/vendor_unified/PS2Recomp",
    [string]$BuildDir = "scratch/build/PS2Recomp_unified_release_ltcg",
    [int]$Parallel = 4,
    [switch]$SkipVendorCleanCheck,
    # Manifest slug for the post-build provenance step (repo copy build-manifests/<slug>.json).
    [string]$Slug = "main_release_ltcg_build",
    # Flag overrides for diagnostic variants (PGO / /Ot trials). Defaults are
    # the canonical recipe; changing them does not alter the default build.
    [string]$CxxFlagsRelease = "/Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-",
    [string]$LinkerFlagsRelease = "/DEBUG:FULL /MAP /LTCG /OPT:REF /OPT:ICF"
)

# Main-side Release LTCG (VS 2022) wrapper (2026-12-14).
# Canonical local performance line for speed/GGPO verification. Mirrors the .114
# unified-buildonly recipe exactly (profiles.json configureCommand, verified against
# C:\Build\HokutoConvert\scratch\build\PS2Recomp_unified_dev_noltcg_ninja\CMakeCache.txt):
#   -G "Visual Studio 17 2022" -DCMAKE_BUILD_TYPE=Release
#   CMAKE_CXX_FLAGS_RELEASE=/Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-
#   CMAKE_EXE_LINKER_FLAGS_RELEASE=/DEBUG:FULL /MAP /LTCG /OPT:REF /OPT:ICF
#   PS2X_ENABLE_LTO=ON + logging options ON (same as .114)
# fp:fast rationale: parity with the .114 verified-fast configuration (~195-198/s
# battle region, addendum 27). fp:fast is self-consistent for a fixed binary, but the
# existing D-test determinism baselines were established on the light (non-fast)
# configuration -> re-verify D tests before using this exe for GGPO determinism claims.
# Default exe for speed/GGPO verification: <BuildDir>/ps2xRuntime/Release/ps2EntryRunner.exe
# The dev_noltcg ninja tree stays iteration-only; its exe must NOT be used for
# performance comparisons (2026-12-01 rule, reports/2026-12-01-review-noltcg-exclusion-report.md).
# Source management condition 2: refuses to build with uncommitted vendor diffs
# (override with -SkipVendorCleanCheck only with explicit user approval).

$ErrorActionPreference = "Stop"

$ProjectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\.."))
if ($SourceDir -notmatch '^[A-Za-z]:\\') { $SourceDir = Join-Path $ProjectRoot $SourceDir }
if ($BuildDir -notmatch '^[A-Za-z]:\\') { $BuildDir = Join-Path $ProjectRoot $BuildDir }

if (-not $SkipVendorCleanCheck) {
    $status = & git -C $SourceDir status --porcelain --untracked-files=no
    if ($LASTEXITCODE -ne 0) { throw "git status failed for $SourceDir" }
    if ($status) {
        throw "vendor tree has uncommitted changes; commit/clean before building (source management condition 2):`n$status"
    }
    $head = & git -C $SourceDir rev-parse HEAD
    Write-Output "vendor clean gate: PASS (HEAD $head)"
}

# Mechanical pre-launch validation (fail-fast; no pre-compilation).
& pwsh -NoProfile -File (Join-Path $PSScriptRoot "prelaunch_check.ps1") -SourceDir $SourceDir -BuildDir $BuildDir -ScriptPaths @($PSCommandPath)
if ($LASTEXITCODE -ne 0) { throw "prelaunch check failed (exit $LASTEXITCODE)" }

if ($Mode -eq "configure" -or -not (Test-Path -LiteralPath (Join-Path $BuildDir "CMakeCache.txt"))) {
    $cmakeArgs = @(
        "-S", $SourceDir,
        "-B", $BuildDir,
        "-G", "Visual Studio 17 2022",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_CXX_FLAGS_RELEASE=$CxxFlagsRelease",
        "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=$LinkerFlagsRelease",
        "-DPS2X_ENABLE_AGRESSIVE_LOGS=ON",
        "-DPS2X_ENABLE_DEBUG_UI=ON",
        "-DPS2X_ENABLE_FFMPEG=ON",
        "-DPS2X_ENABLE_IOP_RPC_TRACE=ON",
        "-DPS2X_ENABLE_LTO=ON",
        "-DPS2X_ENABLE_RUNNER_PCH=ON",
        "-DPS2X_ENABLE_RUNNER_UNITY_BUILD=ON",
        "-DPS2X_ENABLE_RUNTIME_LOGS=ON",
        "-DPS2X_ENABLE_SCCACHE=ON"
    )
    Write-Output "configure: $SourceDir -> $BuildDir"
    & cmake @cmakeArgs
    if ($LASTEXITCODE -ne 0) { throw "cmake configure failed with exit $LASTEXITCODE" }
}

if ($Mode -eq "build") {
    Write-Output "build: cmake --build $BuildDir --config Release --target ps2EntryRunner --parallel $Parallel"
    & cmake --build $BuildDir --config Release --target ps2EntryRunner --parallel $Parallel
    if ($LASTEXITCODE -ne 0) { throw "cmake build failed with exit $LASTEXITCODE" }
    $exe = Join-Path $BuildDir "ps2xRuntime/Release/ps2EntryRunner.exe"
    if (-not (Test-Path -LiteralPath $exe)) { throw "exe not found after build: $exe" }
    $item = Get-Item -LiteralPath $exe
    Write-Output ("exe: {0} bytes, LastWriteTime {1}" -f $item.Length, $item.LastWriteTime)
    # Provenance step (manifest-stale recurrence prevention, 2026-12-15): regenerate
    # the source manifest (sidecar + repo copy) immediately after every successful
    # build so the sidecar exe hash can never go stale, then verify the run gate
    # passes on the fresh exe. Fails the wrapper if either step fails.
    & python (Join-Path $ProjectRoot "tools\build\source_manifest.py") -BuildDir $BuildDir -Slug $Slug
    if ($LASTEXITCODE -ne 0) { throw "source_manifest.py failed with exit $LASTEXITCODE" }
    & python (Join-Path $ProjectRoot "tools\build\check_run_exe.py") -ExePath $exe
    if ($LASTEXITCODE -ne 0) { throw "run-exe gate failed on freshly built exe (exit $LASTEXITCODE)" }
    Write-Output "post-build manifest + run-exe gate: PASS"
}