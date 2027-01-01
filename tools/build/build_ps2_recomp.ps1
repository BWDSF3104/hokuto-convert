# tools/build/build_ps2_recomp.ps1 - Build the ps2_recomp generator only
# (for regeneration / genproof work). Ninja + vcvars64.bat + FMT_UNICODE=OFF
# (stage3_genproof recipe; the VS generator auto-adds /utf-8, which conflicts
# with the top-level add_compile_options(/source-charset:utf-8) -> cl D8016).
# Usage: pwsh -NoProfile -File tools/build/build_ps2_recomp.ps1 `
#   [-SourceDir <dir, default scratch/vendor_unified/PS2Recomp>] `
#   [-BuildDir <dir, default scratch/build/recomp_head>]
# Run from the repo root. Throws (fail-fast) if vcvars64.bat is missing or
# cmake/ninja fails. Produces <BuildDir>/ps2xRecomp/ps2_recomp.exe
# (Ninja single-config; Release/ subdir only with the VS generator).
param(
    [string]$SourceDir = "scratch/vendor_unified/PS2Recomp",
    [string]$BuildDir = "scratch/build/recomp_head"
)
$ErrorActionPreference = "Stop"
$ProjectRoot = (Get-Location).Path
if ($SourceDir -notmatch '^[A-Za-z]:\\') { $SourceDir = Join-Path $ProjectRoot $SourceDir }
if ($BuildDir -notmatch '^[A-Za-z]:\\') { $BuildDir = Join-Path $ProjectRoot $BuildDir }
# Ninja + FMT_UNICODE=OFF (stage3_genproof recipe): the VS generator
# auto-adds /utf-8, which conflicts with the top-level
# add_compile_options(/source-charset:utf-8) -> cl D8016. Ninja needs
# the MSVC environment, so run cmake under vcvars64.bat via cmd.
$Vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path -LiteralPath $Vcvars)) { throw "vcvars64.bat not found: $Vcvars" }
if (-not (Test-Path -LiteralPath (Join-Path $BuildDir "CMakeCache.txt"))) {
    $cfg = "call `"$Vcvars`" >nul && cmake -S `"$SourceDir`" -B `"$BuildDir`" -G Ninja -DCMAKE_BUILD_TYPE=Custom -DFMT_UNICODE=OFF"
    & cmd /c $cfg
    if ($LASTEXITCODE -ne 0) { throw "cmake configure failed with exit $LASTEXITCODE" }
}
& cmd /c "call `"$Vcvars`" >nul && cmake --build `"$BuildDir`" --config Custom --target ps2_recomp --parallel 4"
if ($LASTEXITCODE -ne 0) { throw "cmake build ps2_recomp failed with exit $LASTEXITCODE" }
$exe = Join-Path $BuildDir "ps2xRecomp\ps2_recomp.exe"
if (-not (Test-Path -LiteralPath $exe)) {
    $exe = Join-Path $BuildDir "ps2xRecomp\Release\ps2_recomp.exe"
}
if (-not (Test-Path -LiteralPath $exe)) { throw "ps2_recomp.exe not found under $BuildDir\ps2xRecomp" }
Get-Item -LiteralPath $exe | Select-Object FullName, Length, LastWriteTime
