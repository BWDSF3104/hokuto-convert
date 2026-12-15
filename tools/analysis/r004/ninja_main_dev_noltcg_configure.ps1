param(
    [string]$SourceDir = "scratch/vendor_unified/PS2Recomp",
    [string]$BuildDir = "scratch/build/PS2Recomp_unified_dev_noltcg_ninja",
    [switch]$DryRun
)

# メイン側 Ninja 系統 configure（2026-12-02・review 側 ninja_review_dev_noltcg_configure.ps1 の踏襲。
# 対象ツリーとビルド出力先だけをメイン側へ変更。設定フラグは review 側と同一）。

$ErrorActionPreference = "Stop"

$VsInstallPath = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
$DevShellPath = Join-Path $VsInstallPath "Common7\Tools\Launch-VsDevShell.ps1"
$NinjaPath = Join-Path $VsInstallPath "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"

if (-not (Test-Path -LiteralPath $DevShellPath)) {
    throw "Launch-VsDevShell.ps1 not found: $DevShellPath"
}
if (-not (Test-Path -LiteralPath $NinjaPath)) {
    throw "ninja.exe not found: $NinjaPath"
}

& $DevShellPath -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null

$cmakeArgs = @(
    "-S", $SourceDir,
    "-B", $BuildDir,
    "-G", "Ninja",
    "-DCMAKE_MAKE_PROGRAM=$NinjaPath",
    "-DCMAKE_C_COMPILER=cl",
    "-DCMAKE_CXX_COMPILER=cl",
    "-DCMAKE_BUILD_TYPE=Custom",
    "-DCMAKE_C_FLAGS=/DWIN32 /D_WINDOWS /MD /O2 /Ob2 /DNDEBUG",
    "-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /MD /EHsc /O2 /Ob2 /DNDEBUG",
    "-DCMAKE_EXE_LINKER_FLAGS=/machine:x64 /INCREMENTAL:NO",
    "-DPS2X_BUILD_ANALYZER=OFF",
    "-DPS2X_BUILD_RECOMP=OFF",
    "-DPS2X_BUILD_RUNTIME=ON",
    "-DPS2X_BUILD_STUDIO=OFF",
    "-DPS2X_BUILD_TEST=OFF",
    "-DPS2X_ENABLE_AGRESSIVE_LOGS=ON",
    "-DPS2X_ENABLE_DEBUG_UI=ON",
    "-DPS2X_ENABLE_FFMPEG=ON",
    "-DPS2X_ENABLE_IOP_RPC_TRACE=ON",
    "-DPS2X_ENABLE_LTO=OFF",
    "-DPS2X_ENABLE_RUNNER_PCH=ON",
    "-DPS2X_ENABLE_RUNNER_UNITY_BUILD=ON",
    "-DPS2X_ENABLE_RUNTIME_LOGS=ON",
    "-DPS2X_ENABLE_SCCACHE=ON",
    "-DPS2X_IOP_BUILD_TESTS=OFF",
    "-DPS2X_RUNNER_UNITY_BUILD_BATCH_SIZE=32",
    "-DPS2X_SHOW_WINDOWS_CONSOLE=ON",
    "-DPS2X_STRICT_RETURN_DIAGNOSTICS=OFF"
)

Write-Output "cmake args:"
foreach ($arg in $cmakeArgs) {
    Write-Output "  $arg"
}

if ($DryRun) {
    Write-Output "dry-run: configure command not executed"
    exit 0
}

& cmake @cmakeArgs
exit $LASTEXITCODE
